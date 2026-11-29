# 折叠栏更新说明 / Mod Folders Update Notes

[简体中文](#简体中文) · [English](#english)

## 简体中文

折叠栏是 MO2 左侧模组列表中可折叠的容器。它可以直接收纳模组，也支持「折叠栏 → 分隔栏 → 模组」。分隔栏可以在折叠栏内外移动，也可以独立留在列表中。

- 在左栏右键，选择 **所有模组 → 新建折叠栏…**。对一个或多个模组使用 **发送到… → 折叠栏…**，可按名称搜索目标。分隔栏仍可从同一菜单选择。
- 按优先级排序时，拖动折叠栏可带着里面的分隔栏和模组一起移动。也可用折叠栏的 **发送到…** 菜单移到最高、最低或指定优先级。移动会更新实际优先级，并保留成员的相对顺序。
- 双击栏名可就地改名。右键菜单支持改色、查看成员信息、展开或折叠列表，以及移除折叠栏并保留里面的模组。切换左栏排序或分组时，折叠栏的显示与原生分隔栏对齐。
- 新建档案会继承当前档案的折叠栏、成员、优先级、颜色和展开状态，模组启用状态采用新档案的默认值。复制档案会同时复制所选档案的布局和模组启用状态。之后每个档案各自保存布局。
- 读取旧档案时，MO2 会识别先前用翻译名称保存的 DLC 和未受管理条目，并以固定名称写回，保留原有优先级和折叠栏归属。折叠栏文案随设置中的语言切换，包含简体中文、繁体中文等 15 种译文和英语原文。

备份左栏布局时，请一起保留档案目录中的 `modlist.txt` 和 `modlist-folders.json`。前者记录模组优先级和启用状态，后者记录折叠栏与成员。

### 验证

本分支从上游 `master` 的 `4ba22f0d` 移植 Beta 12 的折叠栏改动，保留该提交的 `2.5.2` 版本资源。使用 Visual Studio 2026、MSVC v145、x64 和 Qt 6.11.1 完成了 `RelWithDebInfo` 的 `organizer` 构建。

隔离档案回归测试覆盖 16 种界面语言、单选和多选发送到折叠栏、整组改变优先级、分隔栏拖入和拖出、双击改名、查看信息，以及新建和复制档案。另用包含旧译名的档案在简体中文下启动，再切到德语重启，两次均保留了优先级、启用状态和成员归属。

## English

Mod Folders are collapsible containers in MO2's left-hand mod list. They can hold mods directly or group them in a **Mod Folder → Separator → Mod** hierarchy. Separators can move into and out of folders or stay on their own in the mod list.

- Right-click in the left pane and choose **All Mods → Create Mod Folder...**. Select one or more mods, then choose **Send to... → Mod Folder...** and search for the destination by name. **Separator...** is available in the same menu.
- When the list is sorted by priority, drag a folder to move it along with its separators and mods. You can also use the folder's **Send to...** menu to move it to the highest, lowest, or a specified priority. Moving a folder updates the actual priorities and preserves the relative order of its members.
- Double-click a folder name to rename it in place. The context menu lets you change its color, view its contents, expand or collapse the list, or remove the folder while keeping its contents in the mod list. Folders display the same way as native separators when you change the sort order or grouping of the left pane.
- A new profile inherits the active profile's folders, members, priorities, colors, and expanded or collapsed states. Mods use the new profile's default enabled states. Copying a profile carries over both the selected profile's layout and its mod enabled states. Each profile then saves its own layout.
- When loading an older profile, MO2 recognizes DLC and unmanaged entries saved under translated names. It saves them under stable names while preserving their priorities and folder membership. Folder text follows the language selected in Settings and is available in English and 15 translations, including Simplified and Traditional Chinese.

To back up the left-pane layout, keep both `modlist.txt` and `modlist-folders.json` from the profile directory. The first file records mod priorities and enabled states. The second records folders and their members.

### Verification

This branch ports the Beta 12 Mod Folders changes onto upstream `master` at `4ba22f0d` and uses that commit's `2.5.2` version resource. The `organizer` target built successfully in the `RelWithDebInfo` configuration for x64 with Visual Studio 2026, MSVC v145, and Qt 6.11.1.

Regression tests with isolated profiles covered all 16 UI languages, sending one or more mods to a folder, moving a whole group by priority, dragging separators into and out of folders, double-click renaming, viewing folder information, and creating and copying profiles. A profile containing older translated names was loaded in Simplified Chinese, then reopened after changing the language to German. Both runs preserved mod priorities, enabled states, and folder membership.
