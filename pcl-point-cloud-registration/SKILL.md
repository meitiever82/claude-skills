---
name: pcl-point-cloud-registration
description: 基于本地 C++ 点云配准项目生成、增强、封装、审查和验证严格 C++11、PCL 1.11.1 的专业点云配准程序。适用于 PCD/PLY 与内存点云输入、粗配准、ICP 精配准、完整流水线、结果评估、固定错误码，以及要求 main.cpp、单一全静态工具类、英文代码注释和完整 Doxygen 的任务；不用于非 PCL 点云库或无依据的算法替换。
---

# PCL Point Cloud Registration

从本地配准项目提炼可直接构建的专业工具程序，同时保持已确认的业务算法、矩阵方向、
参数语义和依赖边界。默认环境固定为 C++11、PCL 1.11.1 和 `pcl::PointXYZ`。

## Required Resources

所有资源路径均相对本 `SKILL.md` 所在目录解析。开始生成或审查前必须完整读取：

1. [references/code-generation-standard.md](references/code-generation-standard.md)：统一代码架构、
   英文与 Doxygen 硬约束。
2. [references/output-contract.md](references/output-contract.md)：类型、字段、模式、错误码和行为契约。
3. [references/workflow-and-validation.md](references/workflow-and-validation.md)：本地项目勘察、
   方案选择、尺度审计、矩阵审计和验证矩阵。

需要新生成代码时，优先复制 [assets/cpp11-pcl111](assets/cpp11-pcl111) 的已验证基线，
再按本地证据做最小适配；不得凭记忆重新手写同一套样板。

## Mandatory Workflow

1. 发现并遵守目标目录内的 `AGENTS.md`。确认项目根目录、输出目录、PCL 版本、构建系统、
   点类型、坐标单位和源点云到目标点云的变换方向。
2. 使用 `rg` 定位加载、无效点清理、降采样、法线、特征、粗配准、ICP、矩阵组合、
   评估、保存、入口与构建配置。读取调用点，禁止仅凭函数名判断业务行为。
3. 形成简短证据表：现有算法链、实际默认参数、距离单位、矩阵方向、输入输出格式、
   失败表现和可用测试。信息无法发现且会实质改变结果时才询问用户。
4. 对照三份参考资料区分硬契约、现有业务逻辑和防御性修复。保留算法顺序与参数语义；
   只修复空指针、空集合、非有限值、异常泄漏、错误码漂移等可靠性缺陷。
5. 在独立输出目录生成 `main.cpp`、固定名称的 `.h/.cpp`、`CMakeLists.txt` 和测试。
   除非用户明确要求集成，不修改原业务文件。
6. 保证头文件只包含一个顶层类，参数、结果与枚举作为其公共嵌套类型；所有处理步骤
   都是静态成员函数。生成代码、注释、消息和测试文本全部为英文 ASCII。
7. 先运行确定性规范检查，再以本机 PCL 1.11.1 进行 Release 编译与 CTest。不得把
   静态检查、其他 PCL 版本或第三方告警描述成目标环境编译通过。
8. 交付时给出原始方案与优化方案的简明对比、生成文件、未改变的业务边界、构建环境、
   测试结果和剩余限制；不解释内部算法原理。

## Non-Negotiable Decisions

- `transform` 始终是将 source 对齐到 target 的 4x4 `Eigen::Matrix4f` 齐次矩阵。
- 本地存在兼容流程时封装该流程；证据不足时使用资产中的 FPFH + SAC-IA + ICP 基线。
- `kFineOnly` 不校验无关 RANSAC 参数；`kCoarseOnly` 不校验无关 ICP 参数。
- 每个公开入口捕获 PCL/标准异常并转换为 `RegistrationSkillResult`，不得向调用方传播。
- `output_aligned_cloud=false` 时不分配返回点云，但矩阵与评估指标仍须有效。
- `main()` 不使用 `argc/argv`，只设置硬编码路径与参数并调用一个高层静态函数。
- 不引入 C++14/17、OpenMP、GUI、可视化、全局可变状态或未要求的点类型泛化。
- 不为了“高级”而无依据替换 ICP/GICP/NDT、改变矩阵组合或添加新的成功门槛。

## Validation Commands

先运行 Skill 自带检查：

```powershell
python <Skill目录>/scripts/validate_skill.py --generated-dir <生成目录>
```

再按照 [references/workflow-and-validation.md](references/workflow-and-validation.md) 使用
PCL 1.11.1 配置 Release 构建并执行 CTest。缺少目标环境时必须明确标注“未完成真实编译”。
