# PCL Point Cloud Registration Skill

一个面向 **Claude / Codex 等 Agent** 的技能:基于你本地已有的点云配准项目,生成 / 增强 /
封装 / 审查 / 验证一套**可直接构建、失败安全**的点云配准程序,同时保持已确认的算法链、
矩阵方向、参数语义和依赖边界。

产出固定结构:`main.cpp` + 单一全静态工具类(`.h`/`.cpp`)+ `CMakeLists.txt` + 冒烟测试,
代码/注释全英文 + 完整 Doxygen,固定错误码,粗配(FPFH + SAC-IA)+ ICP 精配。

> 本版本已适配 **PCL 1.14 / C++17 / Linux(GCC·Clang)**。
> 原始上游为 C++11 / PCL 1.11.1 / 带 MSVC 的版本;本仓库是 Linux + PCL 1.14 改造版。

## 环境要求

- **Linux**(Ubuntu 24.04 等),GCC 或 Clang
- **PCL 1.14**(系统安装,含 `io` `features` `registration` `filters` 组件)
- **C++17**、CMake ≥ 3.13、Eigen(随 PCL)
- Python 3(仅用于自带的 `scripts/validate_skill.py` 结构校验)

Ubuntu 24.04 安装 PCL:

```bash
sudo apt install -y libpcl-dev cmake g++
```

## 安装(Claude Code)

技能放进 Claude Code 的 skills 目录即可。**软链接**方式便于随 `git pull` 更新:

```bash
ln -s "$(pwd)/pcl-point-cloud-registration" ~/.claude/skills/pcl-point-cloud-registration
```

或从本机绝对路径:

```bash
ln -s /home/steve/Documents/GitHub/ztpilot/claude-skills/pcl-point-cloud-registration \
      ~/.claude/skills/pcl-point-cloud-registration
```

不想用软链接就整目录复制:

```bash
cp -r pcl-point-cloud-registration ~/.claude/skills/
```

验证被发现:

```bash
ls ~/.claude/skills/pcl-point-cloud-registration/SKILL.md
```

技能在**会话启动时**加载——装好后**新开一个 Claude Code 会话**才会生效。

> 其它 Agent:Codex CLI 放 `~/.agents/skills/`;opencode 放 `~/.config/opencode/skills/` 或
> `.opencode/skills/`。目录级(项目内)安装用各自的 `.claude/skills/` 等。

## 使用

**方式一:自然语言触发**(推荐)。在目标 C++ 点云配准项目里,新开会话后说:

- 「用 pcl-point-cloud-registration 技能,基于当前项目生成可编译、失败安全的配准工具类」
- 「审查并封装这个 ICP 配准流程,保持算法和矩阵方向不变,产出单一静态类 + CMake + 测试」

技能会:先读目标项目的 `AGENTS.md` 和真实调用点(用 `rg`),建证据表,再对照三份 references
生成/改造代码,**不擅自替换算法**,最后跑结构校验并要求真机 PCL 1.14 编译。

**方式二:直接跑结构校验**(不依赖 Agent):

```bash
python3 scripts/validate_skill.py                      # 校验技能包自身
python3 scripts/validate_skill.py --generated-dir <生成目录>   # 校验一次生成结果
```

**编译已验证基线**(`assets/cpp17-pcl114/`)以确认本机环境 OK:

```bash
cd assets/cpp17-pcl114
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
```

## 目录结构

```
pcl-point-cloud-registration/
├── SKILL.md                         # 技能入口(触发描述 + 强制工作流 + 不可协商约束)
├── README.md                        # 本文件
├── references/
│   ├── code-generation-standard.md  # 代码架构、英文/Doxygen 硬约束
│   ├── output-contract.md           # 类型/字段/模式/错误码/行为契约
│   └── workflow-and-validation.md   # 项目勘察、尺度/矩阵审计、验证矩阵
├── assets/cpp17-pcl114/             # 已验证基线(复制它再最小适配,勿凭记忆重写)
│   ├── main.cpp  *.h  *.cpp  CMakeLists.txt
│   └── tests/registration_skill_smoke_test.cpp
├── scripts/validate_skill.py        # 确定性结构/规范校验
└── agents/openai.yaml               # Codex/OpenAI 元数据
```

## 设计要点

- **证据优先**:读真实调用点而非猜函数名;信息不足且会实质改变结果时才问用户。
- **不可协商约束**:`transform` 固定 source→target 的 `Eigen::Matrix4f`;每个入口捕获异常转
  固定错误码不外抛;`main()` 不用 `argc/argv`;不擅自把 ICP 换成 GICP/NDT、不改矩阵组合。
- **诚实校验**:结构检查通过 ≠ 编译通过;缺 PCL 1.14 目标环境时必须明确标注"未完成真实编译"。

## 许可

沿用上游许可(见 SKILL.md / 仓库)。
