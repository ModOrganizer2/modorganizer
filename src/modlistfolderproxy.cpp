#include "modlistfolderproxy.h"

#include <QFont>
#include <QMimeData>
#include <QUuid>
#include <algorithm>
#include <cstdlib>
#include <limits>
#include <report.h>

#include "modlist.h"
#include "modlistdropinfo.h"
#include "organizercore.h"
#include "profile.h"

namespace
{
const auto FolderMime = QStringLiteral("application/x-mo2-mod-list-folders");
}

ModListFolderProxy::ModListFolderProxy(OrganizerCore& core, QObject* parent)
    : QAbstractProxyModel(parent), m_core(core), m_modList(core.modList())
{}

ModListFolderProxy::~ModListFolderProxy() = default;

void ModListFolderProxy::setProfile(Profile* profile)
{
  m_profile = profile;
  reload();
}

void ModListFolderProxy::reload()
{
  m_folders = m_profile ? ModListFolders::load(QDir(m_profile->absolutePath()))
                        : ModListFolders::Folders{};
  rebuild();
}

void ModListFolderProxy::setSortOrder(Qt::SortOrder order)
{
  if (m_order != order) {
    m_order = order;
    rebuild();
  }
}

void ModListFolderProxy::setSourceModel(QAbstractItemModel* model)
{
  if (model == sourceModel()) {
    return;
  }

  beginResetModel();
  if (sourceModel()) {
    disconnect(sourceModel(), nullptr, this, nullptr);
  }
  QAbstractProxyModel::setSourceModel(model);
  if (model) {
    connect(model, &QAbstractItemModel::modelReset, this, &ModListFolderProxy::reload);
    connect(model, &QAbstractItemModel::layoutChanged, this,
            &ModListFolderProxy::rebuild);
    connect(model, &QAbstractItemModel::rowsInserted, this,
            &ModListFolderProxy::rebuild);
    connect(model, &QAbstractItemModel::rowsRemoved, this,
            &ModListFolderProxy::rebuild);
    connect(model, &QAbstractItemModel::dataChanged, this,
            &ModListFolderProxy::sourceDataChanged);
  }
  buildTree();
  endResetModel();
}

void ModListFolderProxy::rebuild()
{
  beginResetModel();
  buildTree();
  endResetModel();
}

void ModListFolderProxy::buildTree()
{
  m_root = {};
  m_modNodes.clear();
  m_folderNodes.clear();
  m_folderStorage.clear();
  if (!sourceModel() || !m_profile) {
    return;
  }

  const bool ascending       = m_order == Qt::AscendingOrder;
  const bool groupSeparators = sourceModel() != m_modList;
  const auto priorityKey     = [ascending](int priority) {
    return ascending ? priority : -priority - 1;
  };
  const auto& priorities = m_profile->getAllIndexesByPriority();
  m_modNodes.resize(ModInfo::getNumMods());

  QHash<QString, Node*> owners;
  QHash<QString, QString> separators;
  for (const auto& folder : m_folders) {
    auto value      = std::make_unique<Node>();
    value->folderId = folder.id;
    value->parent   = &m_root;
    value->position = ascending ? folder.position : -folder.position;
    auto* item      = value.get();
    m_folderStorage.push_back(std::move(value));
    m_folderNodes.insert(folder.id, item);
    // Add empty folders first so they sort before the mod at the same gap.
    m_root.children.push_back(item);
    for (auto it = folder.members.constBegin(); it != folder.members.constEnd(); ++it) {
      owners.insert(it.key(), item);
      if (!it.value().isEmpty()) {
        separators.insert(it.key(), it.value());
      }
    }
  }

  // Initialize real rows before assigning parents, because an explicit separator
  // can come after its children in the underlying order (e.g. in reverse sorting).
  for (const auto& [priority, mod] : priorities) {
    auto& item      = m_modNodes[mod];
    item.mod        = static_cast<int>(mod);
    item.position   = priorityKey(priority);
    const auto info = ModInfo::getByIndex(mod);
    if (info->isOverwrite()) {
      item.position =
          ascending ? std::numeric_limits<int>::max() : std::numeric_limits<int>::min();
    } else if (info->isBackup() && groupSeparators) {
      item.position =
          ascending ? std::numeric_limits<int>::min() : std::numeric_limits<int>::max();
    }
  }

  Node* outsideSeparator = nullptr;
  const auto add         = [&](const auto& entry) {
    const auto mod  = entry.second;
    const auto info = ModInfo::getByIndex(mod);
    auto* item      = &m_modNodes[mod];
    const auto name = info->internalName();
    auto* folder    = info->hasAutomaticPriority() ? nullptr : owners.value(name);
    Node* parent    = &m_root;
    if (folder) {
      outsideSeparator     = nullptr;
      parent               = folder;
      const auto separator = separators.value(name);
      if (!info->isSeparator() && !separator.isEmpty() &&
          owners.value(separator) == folder) {
        const auto index = ModInfo::getIndex(separator);
        if (index < m_modNodes.size() && ModInfo::getByIndex(index)->isSeparator()) {
          parent = &m_modNodes[index];
        }
      }
    } else if (groupSeparators && !info->hasAutomaticPriority()) {
      if (info->isSeparator()) {
        outsideSeparator = item;
      } else if (outsideSeparator) {
        parent = outsideSeparator;
      }
    }
    item->parent = parent;
    parent->children.push_back(item);
  };
  if (ascending) {
    std::for_each(priorities.begin(), priorities.end(), add);
  } else {
    std::for_each(priorities.rbegin(), priorities.rend(), add);
  }

  const auto finish = [](auto&& finish, Node& parent) -> void {
    for (auto* child : parent.children) {
      finish(finish, *child);
    }
    std::stable_sort(parent.children.begin(), parent.children.end(),
                     [](const Node* left, const Node* right) {
                       return left->position < right->position;
                     });
    for (int i = 0; i < static_cast<int>(parent.children.size()); ++i) {
      parent.children[i]->row = i;
    }
    if (!parent.children.empty() && parent.parent) {
      const int first = parent.children.front()->position;
      parent.position = parent.isFolder() ? first : std::min(parent.position, first);
    }
  };
  finish(finish, m_root);
}

ModListFolderProxy::Node* ModListFolderProxy::node(const QModelIndex& index) const
{
  return static_cast<Node*>(index.internalPointer());
}

QModelIndex ModListFolderProxy::nodeIndex(const Node* item, int column) const
{
  return item && item->parent ? createIndex(item->row, column, item) : QModelIndex();
}

QModelIndex ModListFolderProxy::sourceIndex(int mod, int column) const
{
  const auto index = m_modList->index(mod, column);
  if (auto* proxy = qobject_cast<QAbstractProxyModel*>(sourceModel())) {
    return proxy->mapFromSource(index);
  }
  return index;
}

QModelIndex ModListFolderProxy::mapFromSource(const QModelIndex& source) const
{
  if (!source.isValid() || source.model() != sourceModel()) {
    return {};
  }
  bool ok;
  const auto mod = source.data(ModList::IndexRole).toUInt(&ok);
  return ok && mod < m_modNodes.size() ? nodeIndex(&m_modNodes[mod], source.column())
                                       : QModelIndex();
}

QModelIndex ModListFolderProxy::mapToSource(const QModelIndex& proxy) const
{
  if (!proxy.isValid() || proxy.model() != this || node(proxy)->isFolder()) {
    return {};
  }
  return sourceIndex(node(proxy)->mod, proxy.column());
}

QModelIndex ModListFolderProxy::index(int row, int column,
                                      const QModelIndex& parent) const
{
  if (!hasIndex(row, column, parent)) {
    return {};
  }
  const auto* item = parent.isValid() ? node(parent) : &m_root;
  return nodeIndex(item->children[row], column);
}

QModelIndex ModListFolderProxy::parent(const QModelIndex& child) const
{
  return child.isValid() ? nodeIndex(node(child)->parent) : QModelIndex();
}

int ModListFolderProxy::rowCount(const QModelIndex& parent) const
{
  if (parent.isValid()) {
    return parent.column() == 0 ? static_cast<int>(node(parent)->children.size()) : 0;
  }
  return static_cast<int>(m_root.children.size());
}

int ModListFolderProxy::columnCount(const QModelIndex&) const
{
  return sourceModel() ? m_modList->columnCount() : 0;
}

QVariant ModListFolderProxy::headerData(int section, Qt::Orientation orientation,
                                        int role) const
{
  // Horizontal sections are unchanged, even if the first row is a virtual folder.
  if (orientation == Qt::Horizontal) {
    return m_modList->headerData(section, orientation, role);
  }
  return QAbstractItemModel::headerData(section, orientation, role);
}

QVariant ModListFolderProxy::data(const QModelIndex& index, int role) const
{
  if (!index.isValid()) {
    return {};
  }
  const auto* item = node(index);
  if (!item->isFolder()) {
    return QAbstractProxyModel::data(index, role);
  }
  if (role == FolderIdRole) {
    return item->folderId;
  }
  const auto folder =
      std::ranges::find(m_folders, item->folderId, &ModListFolders::Folder::id);
  if ((role == Qt::DisplayRole || role == Qt::EditRole) &&
      index.column() == ModList::COL_NAME) {
    return folder->name;
  }
  if (role == Qt::FontRole && index.column() == ModList::COL_NAME) {
    QFont font;
    font.setBold(true);
    font.setItalic(true);
    return font;
  }
  if (role == Qt::TextAlignmentRole && index.column() == ModList::COL_NAME) {
    return QVariant(Qt::AlignCenter | Qt::AlignVCenter);
  }
  if ((role == Qt::BackgroundRole ||
       (role == ModList::ScrollMarkRole &&
        m_core.settings().colors().colorSeparatorScrollbar())) &&
      folder->color.isValid()) {
    return folder->color;
  }
  return {};
}

QModelIndex ModListFolderProxy::buddy(const QModelIndex& index) const
{
  // A virtual folder has its own editor and no corresponding source row.
  return index.isValid() && node(index)->isFolder() ? index
                                                    : QAbstractProxyModel::buddy(index);
}

bool ModListFolderProxy::setData(const QModelIndex& index, const QVariant& value,
                                 int role)
{
  if (index.isValid() && node(index)->isFolder()) {
    return role == Qt::EditRole && index.column() == ModList::COL_NAME &&
           renameFolder(node(index)->folderId, value.toString());
  }
  return QAbstractProxyModel::setData(index, value, role);
}

Qt::ItemFlags ModListFolderProxy::flags(const QModelIndex& index) const
{
  if (index.isValid() && node(index)->isFolder()) {
    auto flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled |
                 Qt::ItemIsDropEnabled;
    if (index.column() == ModList::COL_NAME) {
      flags |= Qt::ItemIsEditable;
    }
    return flags;
  }
  return QAbstractProxyModel::flags(index);
}

void ModListFolderProxy::sourceDataChanged(const QModelIndex& first,
                                           const QModelIndex& last,
                                           const QList<int>& roles)
{
  if (!first.isValid() || !last.isValid()) {
    return;
  }
  if (sourceModel() == m_modList || first == last) {
    for (int row = first.row(); row <= last.row(); ++row) {
      const auto mapped = mapFromSource(first.sibling(row, 0));
      if (mapped.isValid()) {
        const auto* item = node(mapped);
        emit dataChanged(nodeIndex(item, first.column()),
                         nodeIndex(item, last.column()), roles);
      }
    }
  } else {
    // The priority proxy can forward a flat range whose endpoints have different
    // parents. Each emitted range must have a single parent in this tree.
    for (const auto& item : m_modNodes) {
      if (item.parent) {
        emit dataChanged(nodeIndex(&item, first.column()),
                         nodeIndex(&item, last.column()), roles);
      }
    }
  }
}

QModelIndex ModListFolderProxy::folderIndex(const QString& id) const
{
  return nodeIndex(m_folderNodes.value(id));
}

bool ModListFolderProxy::isCollapsed(const QString& id) const
{
  const auto folder = std::ranges::find(m_folders, id, &ModListFolders::Folder::id);
  return folder != m_folders.end() && folder->collapsed;
}

bool ModListFolderProxy::commitFolders(const ModListFolders::Folders& folders)
{
  if (!m_profile) {
    return false;
  }
  if (!ModListFolders::save(QDir(m_profile->absolutePath()), folders)) {
    MOBase::reportError(tr("Could not save the mod folders for this profile."));
    return false;
  }
  m_folders = folders;
  return true;
}

QString ModListFolderProxy::createFolder(const QString& name, const QModelIndex& before)
{
  if (!m_profile || name.isEmpty()) {
    return {};
  }
  ModListFolders::Folder folder;
  folder.id   = QUuid::createUuid().toString(QUuid::WithoutBraces);
  folder.name = name;
  auto* item  = before.isValid() ? node(before) : nullptr;
  while (item && item->parent != &m_root) {
    item = item->parent;
  }
  const int row   = item ? item->row : static_cast<int>(m_root.children.size());
  folder.position = sourceModel() ? insertionPriority(&m_root, row)
                    : m_order == Qt::AscendingOrder
                        ? static_cast<int>(m_profile->numMods())
                        : 0;

  auto folders = m_folders;
  auto pos = item && item->isFolder() ? std::ranges::find(folders, item->folderId,
                                                          &ModListFolders::Folder::id)
                                      : folders.end();
  folders.insert(pos, folder);
  if (!commitFolders(folders)) {
    return {};
  }
  rebuild();
  return folder.id;
}

bool ModListFolderProxy::updateFolder(
    const QString& id, const std::function<void(ModListFolders::Folder&)>& update,
    const QList<int>& roles)
{
  auto folders = m_folders;
  auto folder  = std::ranges::find(folders, id, &ModListFolders::Folder::id);
  if (folder == folders.end()) {
    return false;
  }
  update(*folder);
  if (!commitFolders(folders)) {
    return false;
  }
  if (!roles.isEmpty()) {
    if (const auto* item = m_folderNodes.value(id)) {
      emit dataChanged(nodeIndex(item), nodeIndex(item, columnCount() - 1), roles);
    }
  }
  return true;
}

bool ModListFolderProxy::renameFolder(const QString& id, const QString& name)
{
  const auto trimmed = name.trimmed();
  const auto folder  = std::ranges::find(m_folders, id, &ModListFolders::Folder::id);
  if (trimmed.isEmpty() || folder == m_folders.end()) {
    return false;
  }
  return trimmed == folder->name || updateFolder(id,
                                                 [&](auto& entry) {
                                                   entry.name = trimmed;
                                                 },
                                                 {Qt::DisplayRole, Qt::EditRole});
}

void ModListFolderProxy::setFolderColor(const QString& id, const QColor& color)
{
  updateFolder(id,
               [&](auto& folder) {
                 folder.color = color;
               },
               {Qt::BackgroundRole, ModList::ScrollMarkRole});
}

void ModListFolderProxy::setFolderCollapsed(const QString& id, bool collapsed)
{
  if (isCollapsed(id) != collapsed) {
    updateFolder(id, [&](auto& folder) {
      folder.collapsed = collapsed;
    });
  }
}

void ModListFolderProxy::removeFolder(const QString& id)
{
  auto folders = m_folders;
  std::erase_if(folders, [&](const auto& folder) {
    return folder.id == id;
  });
  if (commitFolders(folders)) {
    rebuild();
  }
}

bool ModListFolderProxy::addModToFolder(const QString& id, const QString& modName)
{
  const auto folder = std::ranges::find(m_folders, id, &ModListFolders::Folder::id);
  const auto index  = ModInfo::getIndex(modName);
  if (!m_profile || folder == m_folders.end() || index >= ModInfo::getNumMods()) {
    return false;
  }

  const auto mod = ModInfo::getByIndex(index);
  if (!mod->isRegular() || mod->isSeparator() || mod->hasAutomaticPriority()) {
    return false;
  }

  auto folders    = m_folders;
  auto target     = std::ranges::find(folders, id, &ModListFolders::Folder::id);
  const auto name = mod->internalName();
  if (target->members.contains(name)) {
    return true;
  }
  for (auto& entry : folders) {
    entry.members.remove(name);
  }
  target->members.insert(name, {});
  if (!commitFolders(folders)) {
    return false;
  }
  rebuild();
  return true;
}

ModListFolderProxy::Node* ModListFolderProxy::containingFolder(Node* item) const
{
  for (; item; item = item->parent) {
    if (item->isFolder()) {
      return item;
    }
  }
  return nullptr;
}

QStringList ModListFolderProxy::mimeTypes() const
{
  auto types = m_modList->mimeTypes();
  types.append(FolderMime);
  return types;
}

QMimeData* ModListFolderProxy::mimeData(const QModelIndexList& indexes) const
{
  QStringList folders;
  QModelIndexList mods;
  for (const auto& index : indexes) {
    if (index.column() != 0 || !index.isValid()) {
      continue;
    }
    const auto* item = node(index);
    if (item->isFolder()) {
      folders.append(item->folderId);
    } else if (!ModInfo::getByIndex(item->mod)->hasAutomaticPriority()) {
      mods.append(m_modList->index(item->mod, 0));
    }
  }
  if (folders.isEmpty()) {
    return mods.isEmpty() ? nullptr : m_modList->mimeData(mods);
  }
  for (const auto& index : indexes) {
    if (index.isValid() && index.column() == 0 && !node(index)->isFolder()) {
      const auto* folder = containingFolder(node(index));
      if (!folder || !folders.contains(folder->folderId)) {
        return nullptr;
      }
    }
  }
  auto* data = new QMimeData;
  data->setData(FolderMime, folders.join('\n').toUtf8());
  return data;
}

void ModListFolderProxy::addDropTree(const Node* item, QSet<const Node*>& moving)
{
  moving.insert(item);
  for (const auto* child : item->children) {
    addDropTree(child, moving);
  }
}

std::optional<ModListFolderProxy::Drop>
ModListFolderProxy::planDrop(const QMimeData* data, const ModListDropInfo& info,
                             int row, const QModelIndex& parent) const
{
  Drop drop;
  drop.parent = parent.isValid() ? node(parent) : const_cast<Node*>(&m_root);
  drop.folder = containingFolder(drop.parent);
  drop.row    = row == -1 ? static_cast<int>(drop.parent->children.size()) : row;
  const bool folderDrop = data->hasFormat(FolderMime);
  if ((row == -1 && parent.isValid() && !drop.parent->isFolder() &&
       !ModInfo::getByIndex(drop.parent->mod)->isSeparator()) ||
      (drop.parent != &m_root && folderDrop) ||
      drop.row > static_cast<int>(drop.parent->children.size())) {
    return std::nullopt;
  }

  if (folderDrop) {
    for (const auto& id : QString::fromUtf8(data->data(FolderMime)).split('\n')) {
      const auto* item = m_folderNodes.value(id);
      if (!item) {
        return std::nullopt;
      }
      addDropTree(item, drop.moving);
    }
  } else {
    for (const auto mod : info.rows()) {
      if (mod < 0 || mod >= static_cast<int>(m_modNodes.size())) {
        return std::nullopt;
      }
      const auto* item   = &m_modNodes[mod];
      const auto modInfo = ModInfo::getByIndex(mod);
      if (!item->parent || modInfo->hasAutomaticPriority() ||
          (modInfo->isSeparator() && drop.parent->mod >= 0)) {
        return std::nullopt;
      }
      const auto* owner = containingFolder(item->parent);
      if (modInfo->isSeparator() && (drop.folder || owner)) {
        addDropTree(item, drop.moving);
        if (owner && !drop.folder && !item->children.empty()) {
          drop.detachedSeparators.insert(item);
        }
      } else {
        drop.moving.insert(item);
      }
    }
  }
  if (drop.moving.empty() || drop.moving.contains(drop.parent)) {
    return std::nullopt;
  }
  return drop;
}

int ModListFolderProxy::insertionPriority(const Node* parent, int row) const
{
  const bool ascending = m_order == Qt::AscendingOrder;
  const auto numMods   = static_cast<int>(m_profile->numRegularMods());

  // The gap is given as an ascending priority, even in a descending view.
  const auto boundary = [&](auto&& boundary, const Node* item, bool before) -> int {
    const bool low = before == ascending;
    if (item->mod >= 0 && ModInfo::getByIndex(item->mod)->hasAutomaticPriority()) {
      const auto info = ModInfo::getByIndex(item->mod);
      return info->isBackup() && sourceModel() != m_modList ? 0 : numMods;
    }
    int result = item->mod >= 0 ? m_profile->getModPriority(item->mod) + !low
                 : low          ? numMods
                                : 0;
    for (const auto* child : item->children) {
      const int p = boundary(boundary, child, before);
      result      = low ? std::min(result, p) : std::max(result, p);
    }
    if (item->isFolder() && item->children.empty()) {
      return ascending ? item->position : -item->position;
    }
    return result;
  };

  int position;
  if (row < static_cast<int>(parent->children.size())) {
    position = boundary(boundary, parent->children[row], true);
  } else if (parent != &m_root) {
    position = boundary(boundary, parent, false);
  } else {
    position = ascending ? numMods : 0;
  }
  return std::clamp(position, 0, numMods);
}

bool ModListFolderProxy::moveFolderToPriority(const QString& id, int priority)
{
  const auto* folder = m_folderNodes.value(id);
  if (!m_profile || !folder) {
    return false;
  }

  Drop drop;
  drop.parent = &m_root;
  addDropTree(folder, drop.moving);

  const int rowCount   = static_cast<int>(m_root.children.size());
  const bool ascending = m_order == Qt::AscendingOrder;
  if (priority == Profile::MinimumPriority) {
    drop.row = ascending ? 0 : rowCount;
    return applyDrop(drop);
  }
  if (priority == Profile::MaximumPriority) {
    drop.row = ascending ? rowCount : 0;
    return applyDrop(drop);
  }

  std::vector<int> movingPriorities;
  for (const auto* item : drop.moving) {
    if (item->mod >= 0) {
      movingPriorities.push_back(m_profile->getModPriority(item->mod));
    }
  }
  std::ranges::sort(movingPriorities);
  // Evaluate the priority after removing the source block. Only use gaps between
  // top-level rows so another folder or a collapsed separator cannot be split.
  const int maxPriority = static_cast<int>(m_profile->numRegularMods()) -
                          static_cast<int>(movingPriorities.size());
  priority              = std::clamp(priority, 0, maxPriority);
  auto best =
      std::pair{std::numeric_limits<int>::max(), std::numeric_limits<int>::max()};
  for (int row = 0; row <= rowCount; ++row) {
    const int gap = insertionPriority(&m_root, row);
    const auto removed =
        std::ranges::lower_bound(movingPriorities, gap) - movingPriorities.begin();
    const int position = gap - static_cast<int>(removed);
    const auto candidate =
        std::pair{std::abs(position - priority), std::abs(row - folder->row)};
    if (candidate < best) {
      best     = candidate;
      drop.row = row;
    }
  }
  return applyDrop(drop);
}

bool ModListFolderProxy::applyDrop(const Drop& drop)
{
  const auto& priorities = m_profile->getAllIndexesByPriority();
  const int oldPosition  = insertionPriority(drop.parent, drop.row);
  std::vector<unsigned int> reordered;
  std::vector<unsigned int> block;
  int newPosition = 0;
  for (const auto& [priority, mod] : priorities) {
    if (ModInfo::getByIndex(mod)->hasAutomaticPriority()) {
      continue;
    }
    if (drop.moving.contains(&m_modNodes[mod])) {
      block.push_back(mod);
    } else {
      reordered.push_back(mod);
      newPosition += priority < oldPosition;
    }
  }
  if (!drop.detachedSeparators.empty()) {
    // Outside a folder, the native separator groups the mods that follow it in
    // the current view. Keep its children together when returning to that view.
    const bool descending = m_order == Qt::DescendingOrder;
    if (descending) {
      std::ranges::reverse(block);
    }
    std::vector<unsigned int> grouped;
    grouped.reserve(block.size());
    QSet<const Node*> groupedSeparators;
    for (const auto mod : block) {
      const auto* item = &m_modNodes[mod];
      const auto* separator =
          drop.detachedSeparators.contains(item->parent) ? item->parent : item;
      if (!drop.detachedSeparators.contains(separator)) {
        grouped.push_back(mod);
      } else if (!groupedSeparators.contains(separator)) {
        groupedSeparators.insert(separator);
        grouped.push_back(separator->mod);
        for (const auto* child : separator->children) {
          grouped.push_back(child->mod);
        }
      }
    }
    block = std::move(grouped);
    if (descending) {
      std::ranges::reverse(block);
    }
  }
  reordered.insert(reordered.begin() + newPosition, block.begin(), block.end());

  auto folders = m_folders;
  auto target  = drop.folder ? std::ranges::find(folders, drop.folder->folderId,
                                                 &ModListFolders::Folder::id)
                             : folders.end();
  const QString targetSeparator =
      drop.parent->mod >= 0 ? ModInfo::getByIndex(drop.parent->mod)->name() : QString();
  int rootRow = drop.row;
  if (drop.parent != &m_root) {
    const auto* item = drop.parent;
    while (item->parent != &m_root) {
      item = item->parent;
    }
    rootRow = item->row;
  }
  for (auto& folder : folders) {
    const auto* item = m_folderNodes.value(folder.id);
    if (drop.moving.contains(item)) {
      folder.position = newPosition;
      continue;
    }
    const int old = insertionPriority(&m_root, item->row);
    folder.position =
        old - static_cast<int>(std::ranges::count_if(block, [&](auto mod) {
          return m_profile->getModPriority(mod) < old;
        }));
    const bool after =
        m_order == Qt::AscendingOrder ? item->row >= rootRow : item->row < rootRow;
    if (folder.position > newPosition || (folder.position == newPosition && after)) {
      folder.position += static_cast<int>(block.size());
    }
  }
  for (const auto mod : block) {
    const auto* item  = &m_modNodes[mod];
    const auto* owner = containingFolder(item->parent);
    if (owner && drop.moving.contains(owner)) {
      continue;
    }
    const auto info = ModInfo::getByIndex(mod);
    const auto name = info->internalName();
    for (auto& folder : folders) {
      folder.members.remove(name);
    }
    if (target != folders.end()) {
      const bool parentMoved =
          item->parent->mod >= 0 && drop.moving.contains(item->parent);
      const auto separator = parentMoved
                                 ? ModInfo::getByIndex(item->parent->mod)->name()
                                 : targetSeparator;
      target->members.insert(name, separator);
    }
  }
  const auto rank = [&](const auto& folder) {
    const auto* item = m_folderNodes.value(folder.id);
    // Preserve the order of multiple empty folders that occupy the same gap.
    return std::pair{drop.moving.contains(item) ? rootRow * 2 - 1 : item->row * 2,
                     item->row};
  };
  std::ranges::sort(folders, {}, rank);
  if (!commitFolders(folders)) {
    return false;
  }
  if (!m_modList->applyModOrder(reordered)) {
    rebuild();
  }
  return true;
}

bool ModListFolderProxy::canDropMimeData(const QMimeData* data, Qt::DropAction action,
                                         int row, int column,
                                         const QModelIndex& parent) const
{
  if (!m_profile || !data || action == Qt::IgnoreAction) {
    return false;
  }
  const ModListDropInfo info(data, m_core);
  if (data->hasFormat(FolderMime) || info.isModDrop()) {
    return action == Qt::MoveAction && planDrop(data, info, row, parent).has_value();
  }
  if (parent.isValid() && containingFolder(node(parent)) && !info.isLocalFileDrop()) {
    const auto* target = node(parent);
    if (!target->isFolder() || !info.isExternalArchiveDrop()) {
      return false;
    }
  }
  if (info.isLocalFileDrop()) {
    return parent.isValid() && !node(parent)->isFolder() &&
           m_modList->canDropMimeData(data, action, row, column,
                                      m_modList->index(node(parent)->mod, 0));
  }
  return info.isValid();
}

bool ModListFolderProxy::dropMimeData(const QMimeData* data, Qt::DropAction action,
                                      int row, int column, const QModelIndex& parent)
{
  if (!canDropMimeData(data, action, row, column, parent)) {
    return false;
  }
  const ModListDropInfo info(data, m_core);
  if (data->hasFormat(FolderMime) || info.isModDrop()) {
    return applyDrop(*planDrop(data, info, row, parent));
  }
  if (info.isLocalFileDrop()) {
    return m_modList->dropMimeData(data, action, row, column,
                                   m_modList->index(node(parent)->mod, 0));
  }
  const auto* item = parent.isValid() ? node(parent) : &m_root;
  if (item->isFolder() && info.isExternalArchiveDrop()) {
    const int priority = insertionPriority(
        item, row < 0 ? static_cast<int>(item->children.size()) : row);
    emit externalArchiveDroppedOnFolder(info.externalUrl(), priority, item->folderId);
    return true;
  }
  const int priority =
      insertionPriority(item, row < 0 ? static_cast<int>(item->children.size()) : row);
  const auto& priorities = m_profile->getAllIndexesByPriority();
  const auto it          = priorities.lower_bound(priority);
  const auto mod = it == priorities.end() || ModInfo::getByIndex(it->second)->isBackup()
                       ? ModInfo::getIndex(ModInfo::getOverwrite()->name())
                       : it->second;
  return m_modList->dropMimeData(data, action, mod, column, {});
}
