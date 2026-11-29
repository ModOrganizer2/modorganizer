#ifndef MODLISTFOLDERS_H
#define MODLISTFOLDERS_H

#include <QColor>
#include <QDir>
#include <QMap>
#include <QString>
#include <vector>

namespace ModListFolders
{
struct Folder
{
  QString id;
  QString name;
  QColor color;
  bool collapsed = false;
  int position   = 0;  // gap in ascending priority order, used for empty folders

  // Internal mod name -> internal name of its separator, or empty for a direct member.
  QMap<QString, QString> members;
};

using Folders = std::vector<Folder>;

Folders load(const QDir& profile);
bool save(const QDir& profile, const Folders& folders);
void renameMember(const QDir& profile, const QString& oldName, const QString& newName);
}  // namespace ModListFolders

#endif  // MODLISTFOLDERS_H
