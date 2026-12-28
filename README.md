**vibe coding & slop code 声明**：本项目大量使用 AI 辅助编程，代码中可能存在冗余、疏漏和未经充分测试的部分。遇到问题时，欢迎在 [Issues](https://github.com/rmzmcx/OutsideSTGPatch/issues) 反馈游戏版本、补丁设置和复现步骤。

简体中文 | [English](README.en.md) | [日本語](README.ja.md)

# OutsideSTGPatch

OutsideSTGPatch 是为「外之人」开发的弹幕射击游戏制作的高刷新率补丁。它可以让游戏使用 Flip Discard，并根据游戏输入和对象的运动数据外推位置，在不改变游戏逻辑帧率的情况下，让自机、子机和弹幕的移动更流畅。

## 支持游戏

| 作品 | 支持版本（Steam x64） | Flip Discard | B 方案补帧 | 游戏内设置 | 呈现帧率显示 |
| --- | --- | :---: | :---: | :---: | :---: |
| Like Dreamer | v2.20 | ✅ | ✅ | ✅ | ✅ |
| CosmoDreamer | v2.40 | ✅ | ✅ | ✅ | ✅ |

## 使用方法

从 [Releases](https://github.com/rmzmcx/OutsideSTGPatch/releases) 下载并解压补丁。启动游戏前请先运行 Steam。

- 使用方法：
  - 将补丁文件放在游戏根目录
  - 双击 `osp_loader.exe` 启动游戏，或者在Steam右键库里的游戏→属性→通用→启动选项中填入 `"游戏完整目录\osp_loader.exe" %command%` 后使用Steam直接启动游戏

请将 `osp_loader.exe` 和 `OutsideSTGPatch.dll` 放在游戏主程序旁边。使用 Steam 启动选项时，将“游戏完整目录”替换为实际路径，保留双引号和 `%command%`。

## 游戏内设置

按 `Ctrl + Shift + O` 打开或关闭面板。在“按键”页可修改快捷键，切换简体中文、英语或日语。设置保存在各自游戏根目录的 `OutsideSTGPatch.ini` 中。

- **补帧**默认跟随屏幕刷新率。也可选择最大整数倍、指定倍数、固定帧率或关闭。自机与子机、自机弹、敌弹可分别开关。
- **呈现帧率**可在“信息”页查看。若想在游玩时持续查看，可在“配置”页勾选“左下角显示呈现帧率”。
- **Flip Discard** 默认开启。更改此项或游戏内面板的启用状态后，需要重启游戏。
