# Home Coming: Candy Master

> 三消 + 障碍物清除 游戏 Demo · Cocos2d-x 4.0 · C++17 · CMake

交换相邻糖果达成 3 连消除、生成特殊道具，在 **30 步**内清除棋盘底部 **33 个橙色行李箱**即可通关。
720×960 竖屏，Windows (Win32) 平台。

- 演示录屏：[屏幕录制 2026-06-19 095611.mp4](屏幕录制%202026-06-19%20095611.mp4)
- 详细设计：[项目说明文档.docx](项目说明文档.docx)

## 玩法

- 点击相邻的两个元素交换位置，同行/同列 3 连及以上消除
- 4 连生成**火箭**（横/竖清除），5 连生成**彩虹球**（清除全屏同色），L/T 型生成**炸弹**（范围爆炸），另有**螺旋桨飞行器**
- 道具之间可联动（Combo），连锁最多 10 层
- 行李箱不可点击、不参与普通匹配，只能被道具或生成道具时的冲击波摧毁

## 特性

- **棋盘**：9 × 8，元素类型 / 道具类型 / 障碍物 / 空位四元状态
- **匹配**：并查集合并交叉匹配组，支持 3/4/5 连与 L/T 型判定
- **道具**：4 种特殊道具 + 激活、联动、链式触发
- **重力和填充**：逐列下落（220 px/s），顶部随机填充，轻度防连
- **状态机**：IDLE → SWAPPING → MATCHING → ANIMATING → GRAVITY → FILLING → CHECKING
- **音频**：Cocos2d-x AudioEngine，BGM 循环 + 12 种音效
- **性能**：对象池 / 精灵池，预创建复用，减少运行时分配
- **数据**：SQLite3 数据层（当前为存根）

## 目录结构

```
SanXiao/
├── Source/
│   ├── Application/      # 入口 + 主场景（状态机、流程串联）
│   ├── GameLogic/        # 纯逻辑层（零引擎依赖）：棋盘、匹配、重力、道具
│   ├── UI/               # 渲染、输入、精灵池
│   ├── Audio/            # 音频管理
│   ├── EngineWrapper/    # 动作队列、通用对象池模板
│   └── Database/         # SQLite3 数据层
├── Resources/            # 运行时资源（构建时自动复制到 exe 同级）
├── ziyuan/               # 原始美术/音频资源（含 .tps 工程文件）
├── CMakeLists.txt
└── 项目说明文档.docx
```

## 环境要求

| 依赖 | 版本 |
|---|---|
| 系统 | Windows 10 / 11 |
| 编译器 | Visual Studio 2022（安装「使用 C++ 的桌面开发」工作负载） |
| CMake | 3.20+ |
| 引擎 | Cocos2d-x 4.0（`v4` 分支） |

## 构建

**1. 克隆本仓库**

```bash
git clone https://github.com/Alexzhudongwan/San-xiao.git
cd San-xiao
```

**2. 放入 Cocos2d-x 4.0 引擎**

仓库不包含引擎源码（`cocos2d/` 已加入 `.gitignore`）。把 Cocos2d-x `v4` 分支克隆到项目根目录的 `cocos2d/`：

```bash
git clone --depth 1 -b v4 https://github.com/cocos2d/cocos2d-x.git cocos2d
```

**3. 配置并编译**（Win32 目标）

```bash
cmake -B build -G "Visual Studio 17 2022" -A Win32
cmake --build build --config Debug -j 8
```

**4. 运行**

```bash
.\build\Debug\HomeComingCandyMaster.exe
```

构建后会自动把 `Resources/` 以及运行所需 DLL（glew32、zlib1、OpenAL32、libmpg123、Ogg/Vorbis 系列）复制到 exe 同级目录，无需手动处理。

## 操作

- 点击选择元素，再点击相邻元素交换
- 点击道具可直接激活
- 右上角显示剩余步数（30），左上角显示剩余行李箱（33）

## 已知问题

1. **连锁过长**：彩虹球全屏清除后下落填充可能生成新的 4/5 连，引发长连锁。已用 `MAX_CHAIN_DEPTH=10` 保护，连锁期间玩家无法操作。
2. **螺旋桨飞行器**：无行李箱时回退为找最近同色元素，清除范围较小（目标 + 邻域，非 3×3）。
3. **填充算法**：仅做轻度拦截（检查左侧 2 格与上方 2 格、最多重试 3 次），仍可能生成自动匹配。
4. **屏幕震动**：BOOM 与螺旋桨的震屏通过移动场景实现，连续触发可能使场景位置偏移。
5. **音频模块**：依赖 `cocos2d/cocos/CMakeLists.txt` 中的音频配置启用；MP3 解码依赖 `libmpg123.dll`。
6. **性能**：落雪粒子每 0.15s 生成 3 片，长时间运行可能积累 DrawNode；落地后通过 `RemoveSelf` 清理，帧率低时可能堆积。

## 许可

仅用于学习与演示。
