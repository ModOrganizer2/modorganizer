#ifndef MODLISTFOLDERPROXY_H
#define MODLISTFOLDERPROXY_H

#include "modlistfolders.h"

#include <QAbstractProxyModel>
#include <QHash>
#include <QUrl>
#include <functional>
#include <memory>
#include <optional>

class ModList;
class ModListDropInfo;
class OrganizerCore;
class Profile;

// Adds virtual folders to the mod list. Only real mods map to the source model.
class ModListFolderProxy : public QAbstractProxyModel
{
  Q_OBJECT

public:
  static constexpr int FolderIdRole = Qt::UserRole + 100;

  explicit ModListFolderProxy(OrganizerCore& core, QObject* parent = nullptr);
  ~ModListFolderProxy() override;

  void setProfile(Profile* profile);
  void setSortOrder(Qt::SortOrder order);
  void setSourceModel(QAbstractItemModel* model) override;

  bool hasFolders() const { return !m_folders.empty(); }
  QModelIndex folderIndex(const QString& id) const;
  bool isCollapsed(const QString& id) const;
  QString createFolder(const QString& name, const QModelIndex& before = {});
  bool renameFolder(const QString& id, const QString& name);
  void setFolderColor(const QString& id, const QColor& color);
  void setFolderCollapsed(const QString& id, bool collapsed);
  void removeFolder(const QString& id);
  bool moveFolderToPriority(const QString& id, int priority);
  bool addModToFolder(const QString& id, const QString& modName);

  QModelIndex mapFromSource(const QModelIndex& source) const override;
  QModelIndex mapToSource(const QModelIndex& proxy) const override;
  QModelIndex index(int row, int column, const QModelIndex& parent = {}) const override;
  QModelIndex parent(const QModelIndex& child) const override;
  int rowCount(const QModelIndex& parent = {}) const override;
  bool hasChildren(const QModelIndex& parent = {}) const override
  {
    return rowCount(parent) > 0;
  }
  int columnCount(const QModelIndex& parent = {}) const override;
  QVariant headerData(int section, Qt::Orientation orientation,
                      int role) const override;
  QModelIndex buddy(const QModelIndex& index) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  bool setData(const QModelIndex& index, const QVariant& value, int role) override;
  Qt::ItemFlags flags(const QModelIndex& index) const override;
  QMimeData* mimeData(const QModelIndexList& indexes) const override;
  QStringList mimeTypes() const override;
  bool canDropMimeData(const QMimeData* data, Qt::DropAction action, int row,
                       int column, const QModelIndex& parent) const override;
  bool dropMimeData(const QMimeData* data, Qt::DropAction action, int row, int column,
                    const QModelIndex& parent) override;

signals:
  void externalArchiveDroppedOnFolder(const QUrl& url, int priority,
                                      const QString& folderId);

private:
  struct Node
  {
    int mod = -1;
    QString folderId;
    Node* parent = nullptr;
    std::vector<Node*> children;
    int row      = 0;
    int position = 0;

    bool isFolder() const { return !folderId.isEmpty(); }
  };

  struct Drop
  {
    Node* parent = nullptr;
    int row      = 0;
    Node* folder = nullptr;
    QSet<const Node*> moving;
    QSet<const Node*> detachedSeparators;
  };

  Node* node(const QModelIndex& index) const;
  QModelIndex nodeIndex(const Node* node, int column = 0) const;
  QModelIndex sourceIndex(int mod, int column) const;
  Node* containingFolder(Node* node) const;
  void reload();
  void rebuild();
  void buildTree();
  void sourceDataChanged(const QModelIndex& first, const QModelIndex& last,
                         const QList<int>& roles);
  bool commitFolders(const ModListFolders::Folders& folders);
  bool updateFolder(const QString& id,
                    const std::function<void(ModListFolders::Folder&)>& update,
                    const QList<int>& roles = {});
  static void addDropTree(const Node* item, QSet<const Node*>& moving);
  std::optional<Drop> planDrop(const QMimeData* data, const ModListDropInfo& info,
                               int row, const QModelIndex& parent) const;
  bool applyDrop(const Drop& drop);
  int insertionPriority(const Node* parent, int row) const;

  OrganizerCore& m_core;
  ModList* m_modList;
  Profile* m_profile    = nullptr;
  Qt::SortOrder m_order = Qt::AscendingOrder;
  ModListFolders::Folders m_folders;
  Node m_root;
  std::vector<Node> m_modNodes;
  QHash<QString, Node*> m_folderNodes;
  std::vector<std::unique_ptr<Node>> m_folderStorage;
};

#endif  // MODLISTFOLDERPROXY_H
