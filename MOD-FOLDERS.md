# 折叠栏更新说明

折叠栏是 MO2 左侧模组列表中可折叠的容器。它可以直接收纳模组，也支持「折叠栏 → 分隔栏 → 模组」。分隔栏可以在折叠栏内外移动，也可以独立留在列表中。

- 在左栏右键，选择 **所有模组 → 新建折叠栏…**。对一个或多个模组使用 **发送到… → 折叠栏…**，可按名称搜索目标。分隔栏仍可从同一菜单选择。
- 按优先级排序时，拖动折叠栏可带着里面的分隔栏和模组一起移动。也可用折叠栏的 **发送到…** 菜单移到最高、最低或指定优先级。移动会更新实际优先级，并保留成员的相对顺序。
- 双击栏名可就地改名。右键菜单支持改色、查看成员信息、展开或折叠列表，以及移除折叠栏并保留里面的模组。切换左栏排序或分组时，折叠栏的显示与原生分隔栏对齐。
- 新建档案会继承当前档案的折叠栏、成员、优先级、颜色和展开状态，模组启用状态采用新档案的默认值。复制档案会同时复制所选档案的布局和模组启用状态。之后每个档案各自保存布局。
- 读取旧档案时，MO2 会识别先前用翻译名称保存的 DLC 和未受管理条目，并以固定名称写回，保留原有优先级和折叠栏归属。折叠栏文案随设置中的语言切换，包含简体中文、繁体中文等 15 种译文和英语原文。

备份左栏布局时，请一起保留档案目录中的 `modlist.txt` 和 `modlist-folders.json`。前者记录模组优先级和启用状态，后者记录折叠栏与成员。

## 验证

本分支从上游 `master` 的 `4ba22f0d` 移植 Beta 12 的折叠栏改动，保留该提交的 `2.5.2` 版本资源。使用 Visual Studio 2026、MSVC v145、x64 和 Qt 6.11.1 完成了 `RelWithDebInfo` 的 `organizer` 构建。

隔离档案回归测试覆盖 16 种界面语言、单选和多选发送到折叠栏、整组改变优先级、分隔栏拖入和拖出、双击改名、查看信息，以及新建和复制档案。另用包含旧译名的档案在简体中文下启动，再切到德语重启，两次均保留了优先级、启用状态和成员归属。

## English summary

Mod Folders add collapsible groups to the left mod list. They can contain mods and separators. Dragging a folder in priority view or using its **Send to** menu moves the entire block and preserves its internal order. Mods can be sent to a searchable folder picker. The folder menu supports inline renaming, color, member info, and removal that keeps its contents in the mod list.

Creating a profile inherits the current folder layout and priority order. Copying a profile also copies the selected profile's enabled states. Existing localized DLC and unmanaged entry names are migrated to stable names so saved priorities and folder membership survive a language change and restart. Folder controls and menus follow the language selected in Settings.

The `organizer` target built successfully with Visual Studio 2026, MSVC v145 and Qt 6.11.1. Isolated-profile tests covered all 16 UI languages, grouping and separator drag and drop, profile creation and copying, and legacy order and membership across a restart in another language.
