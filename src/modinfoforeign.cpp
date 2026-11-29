#include "modinfoforeign.h"

#include "iplugingame.h"
#include "organizercore.h"
#include "shared/appconfig.h"
#include "utility.h"

#include <QCoreApplication>
#include <QDir>
#include <QTranslator>
#include <set>

using namespace MOBase;
using namespace MOShared;

namespace
{
  constexpr auto DlcPrefix = QT_TRANSLATE_NOOP("ModInfoForeign", "DLC: ");
  constexpr auto CCPrefix = QT_TRANSLATE_NOOP("ModInfoForeign", "Creation Club: ");
  constexpr auto UnmanagedPrefix = QT_TRANSLATE_NOOP("ModInfoForeign", "Unmanaged: ");

  const auto& legacyPrefixes()
  {
    static const auto prefixes = [] {
      std::set<std::pair<QString, QString>> aliases;
      const QDir translations(QCoreApplication::applicationDirPath() + "/translations");
      const auto pattern = QString::fromStdWString(AppConfig::translationPrefix()) +
                           "_*.qm";
      // A profile can be read before translators are installed, or after the user
      // switches languages. Read the old name prefixes from the catalogs directly.
      for (const auto& file : translations.entryList({pattern}, QDir::Files)) {
        QTranslator translator;
        if (!translator.load(translations.absoluteFilePath(file))) {
          continue;
        }
        for (const auto* prefix : {DlcPrefix, CCPrefix, UnmanagedPrefix}) {
          const auto translated = translator.translate("ModInfoForeign", prefix);
          const auto internal = QString::fromLatin1(prefix);
          if (!translated.isEmpty() && translated != internal) {
            aliases.emplace(translated, internal);
          }
        }
      }
      return aliases;
    }();
    return prefixes;
  }
}

QString ModInfoForeign::legacyInternalName(const QString& storedName)
{
  if (ModInfo::getIndex(storedName) != UINT_MAX) {
    return {};
  }

  QString result;
  for (const auto& [translated, internal] : legacyPrefixes()) {
    if (!storedName.startsWith(translated)) {
      continue;
    }
    const auto candidate = internal + storedName.mid(translated.size());
    const auto index = ModInfo::getIndex(candidate);
    if (index == UINT_MAX || !ModInfo::getByIndex(index)->isForeign()) {
      continue;
    }
    if (!result.isEmpty() && result != candidate) {
      return {};  // Do not guess when two different mods match.
    }
    result = candidate;
  }
  return result;
}

QDateTime ModInfoForeign::creationTime() const
{
  return m_CreationTime;
}

std::vector<ModInfo::EFlag> ModInfoForeign::getFlags() const
{
  std::vector<ModInfo::EFlag> result = ModInfoWithConflictInfo::getFlags();
  result.push_back(FLAG_FOREIGN);

  if (m_PluginSelected) {
    result.push_back(ModInfo::FLAG_PLUGIN_SELECTED);
  }

  return result;
}

int ModInfoForeign::getHighlight() const
{
  return m_PluginSelected ? ModInfo::HIGHLIGHT_PLUGIN : ModInfo::HIGHLIGHT_NONE;
}

QString ModInfoForeign::getDescription() const
{
  return tr("This pseudo mod represents content managed outside MO. It isn't modified "
            "by MO.");
}

ModInfoForeign::ModInfoForeign(const QString& modName, const QString& referenceFile,
                               const QStringList& archives, ModInfo::EModType modType,
                               OrganizerCore& core)
    : ModInfoWithConflictInfo(core), m_ReferenceFile(referenceFile),
      m_Archives(archives), m_ModType(modType)
{
  m_CreationTime          = QFileInfo(referenceFile).birthTime();
  IPluginGame const* game = core.managedGame();
  QList<QDir> directories = {game->dataDirectory()};
  directories.append(game->secondaryDataDirectories().values());
  for (QDir directory : directories) {
    if (referenceFile.startsWith(directory.absolutePath(), Qt::CaseInsensitive)) {
      m_BaseDirectory = directory.absolutePath();
    }
  }
  const char* prefix = UnmanagedPrefix;
  switch (modType) {
  case ModInfo::EModType::MOD_DLC:
    prefix = DlcPrefix;
    break;
  case ModInfo::EModType::MOD_CC:
    prefix = CCPrefix;
    break;
  default:
    break;
  }
  m_Name         = tr(prefix) + modName;
  m_InternalName = QString::fromLatin1(prefix) + modName;
}
