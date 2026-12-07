# 第三方组件声明

xlsOne 纯 C 版只使用允许商业分发的 C 语言组件。发布安装包时应保留本文件，
并一并提供各组件的完整许可证文本。

| 组件 | 用途 | 许可证 |
| --- | --- | --- |
| SDL 2 | 桌面窗口、输入与渲染 | zlib License |
| sdl2-compat / SDL 3（使用系统兼容库时） | SDL2 接口兼容与实际运行时 | zlib License |
| Nuklear 4.13.3 | 即时模式控件 | MIT License / Public Domain |
| cJSON 1.7.18 | AI 协议、模板方案及授权响应解析 | MIT License |
| Monocypher 4.0.2 | Ed25519 授权签名验证 | BSD-2-Clause / CC0-1.0 |
| zlib | ZIP Deflate 解压与压缩 | zlib License |
| Expat | OOXML 解析 | MIT License |
| libcurl | 用户自备模型服务的 HTTPS 请求 | curl License（MIT/X 衍生） |

官方许可证来源：

- SDL: <https://www.libsdl.org/license.php>
- Nuklear: <https://github.com/Immediate-Mode-UI/Nuklear/blob/4.13.3/LICENSE>
- cJSON: <https://github.com/DaveGamble/cJSON/blob/v1.7.18/LICENSE>
- Monocypher: <https://monocypher.org/licence/>
- zlib: <https://zlib.net/zlib_license.html>
- Expat: <https://github.com/libexpat/libexpat/blob/master/COPYING>
- libcurl: <https://curl.se/docs/copyright.html>（完整文本见 licenses/CURL-LICENSE.txt）

这些许可证不要求购买 Qt 商业许可证，也不向 Qt 链接。各许可证仍可能要求保留
版权和许可声明；打包者应遵守对应文本。
