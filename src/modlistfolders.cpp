#include "modlistfolders.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>

#include "log.h"
#include "modinfoforeign.h"

namespace ModListFolders
{
  namespace
  {
    QString fileName(const QDir& profile)
    {
      return profile.filePath("modlist-folders.json");
    }
  }

  Folders load(const QDir& profile)
  {
    QFile file(fileName(profile));
    if (!file.exists()) {
      return {};
    }
    if (!file.open(QIODevice::ReadOnly)) {
      MOBase::log::error("could not open {}: {}", file.fileName(), file.errorString());
      return {};
    }

    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isArray()) {
      MOBase::log::error("invalid mod folders file: {}", file.fileName());
      return {};
    }

    Folders folders;
    QSet<QString> ids;
    QSet<QString> memberNames;
    for (const auto& value : document.array()) {
      const auto object = value.toObject();
      Folder folder;
      folder.id        = object.value("id").toString();
      folder.name      = object.value("name").toString();
      folder.color     = QColor(object.value("color").toString());
      folder.collapsed = object.value("collapsed").toBool();
      folder.position  = object.value("position").toInt();
      if (folder.id.isEmpty() || folder.name.isEmpty() || ids.contains(folder.id)) {
        continue;
      }

      ids.insert(folder.id);
      const auto members = object.value("members").toObject();
      for (auto it = members.constBegin(); it != members.constEnd(); ++it) {
        if (!it.key().isEmpty() && !memberNames.contains(it.key())) {
          memberNames.insert(it.key());
          folder.members.insert(it.key(), it.value().toString());
        }
      }
      folders.push_back(std::move(folder));
    }

    // Migrate legacy keys in memory. A stable key anywhere in the file wins over
    // an old translated duplicate. Keep unknown names for mods that may return.
    for (auto& folder : folders) {
      const auto members = folder.members;
      for (auto it = members.cbegin(); it != members.cend(); ++it) {
        const auto name = ModInfoForeign::legacyInternalName(it.key());
        if (name.isEmpty()) {
          continue;
        }
        folder.members.remove(it.key());
        if (!memberNames.contains(name)) {
          folder.members.insert(name, it.value());
          memberNames.insert(name);
        }
      }
    }
    return folders;
  }

  bool save(const QDir& profile, const Folders& folders)
  {
    QJsonArray array;
    for (const auto& folder : folders) {
      QJsonObject members;
      for (auto it = folder.members.constBegin(); it != folder.members.constEnd(); ++it) {
        members.insert(it.key(), it.value());
      }
      array.append(QJsonObject{
          {"id", folder.id},
          {"name", folder.name},
          {"color", folder.color.isValid() ? folder.color.name(QColor::HexArgb)
                                           : QString()},
          {"collapsed", folder.collapsed},
          {"position", folder.position},
          {"members", members},
      });
    }

    const auto bytes = QJsonDocument(array).toJson();
    QSaveFile file(fileName(profile));
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() ||
        !file.commit()) {
      MOBase::log::error("could not save {}: {}", file.fileName(), file.errorString());
      return false;
    }
    return true;
  }

  void renameMember(const QDir& profile, const QString& oldName, const QString& newName)
  {
    auto folders = load(profile);
    for (auto& folder : folders) {
      if (!folder.members.contains(oldName)) {
        continue;
      }
      const auto separator = folder.members.take(oldName);
      folder.members.insert(newName, separator);
      for (auto& parent : folder.members) {
        if (parent == oldName) {
          parent = newName;
        }
      }
      save(profile, folders);
      return;
    }
  }
}
