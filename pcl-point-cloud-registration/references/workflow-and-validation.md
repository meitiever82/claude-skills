# 项目提炼与验证流程

## 本地证据勘察

按以下顺序使用 `rg` 定位并阅读调用上下文：

1. `SampleConsensusInitialAlignment`、`SampleConsensusPrerejective`、`FPFH`、
   `IterativeClosestPoint`、`getFinalTransformation`、`getFitnessScore`。
2. `VoxelGrid`、`removeNaNFromPointCloud`、`NormalEstimation`、搜索半径和距离阈值。
3. `loadPCDFile`、`loadPLYFile`、源/目标赋值、矩阵应用、保存和公开调用入口。
4. 相邻头文件、实现、`CMakeLists.txt`、`colcon`/`ament` 配置、测试和局部 `AGENTS.md`。

生成前记录：算法顺序、实际生效默认值、点云单位、source/target 方向、矩阵组合方式、
输入格式、输出行为、失败表现、PCL 版本与编译架构。名称不是证据，必须读调用点。

## 原始方案与优化方案

交付优化任务时必须简要对比：

| 维度 | 原始方案 | 优化方案 |
|---|---|---|
| 架构 | 记录发现的自由函数、全局状态或耦合入口 | 单一不可实例化类、嵌套契约类型、全静态分步接口 |
| 失败 | 记录异常、崩溃、无效值或模糊返回 | 固定 0–5 错误码、英文消息、单位阵失败结果 |
| 质量 | 记录原指标与矩阵处理 | 有限值检查、统一最终对应评估、明确 source-to-target |
| 构建 | 记录原标准、版本和组件 | C++17、PCL 1.14、指定四组件 |

只对实际发现的差异做陈述，不虚构原实现缺陷。

## 方案选择边界

- 本地已有完整且依赖兼容的流程时，保持算法顺序、矩阵方向和参数语义。
- 代码片段不完整或与 UI/全局状态强耦合时，使用资产基线，仅迁移有证据的业务参数。
- 可修复空指针、空点云、除零、非有限值、异常泄漏和错误码缺失，不复制崩溃缺陷。
- 无证据时不得在 ICP、GICP、NDT 间替换，不得新增关键点、OpenMP、可视化或质量门槛。
- 多处默认值冲突时，以实际公开入口最终传入值为准；无法确定则保留基线并报告假设。

## 参数尺度审计

- 确认单位来自文件元数据、坐标范围、业务文档或调用参数，禁止只凭模型尺寸猜测。
- `voxel_leaf_size < normal_radius < fpfh_radius` 是基线尺度关系；本地已验证关系优先。
- RANSAC/ICP/评估的对应距离必须与体素和场景单位同尺度调整。
- 仅精模式不因无关粗配准参数失败，反之亦然。
- 禁止静默把毫米输入套用米制默认值；不确定时保留默认值并明确风险。

## 矩阵与评估审计

- 明确变换是 source-to-target，并检查最终矩阵底行接近 `[0, 0, 0, 1]` 且元素有限。
- 完整模式调用带初值的 ICP 后，`getFinalTransformation()` 已是最终组合矩阵，不重复相乘。
- 指标在统一最终矩阵上重新计算，使三种模式可比较；没有有效最近邻对应时按阶段失败。
- `fitness_score` 是平均平方距离，`rmse` 是其平方根，二者均须有限且非负。
- 返回对齐点云使用清理后的原分辨率 source，不使用降采样结果替代。

## 构建

PCL 的 CMake 组件名不带 `pcl_` 前缀。固定 C++17 并使用
`find_package(PCL 1.14 REQUIRED COMPONENTS io features registration filters)`。
Linux/GCC 环境用 `cmake -DCMAKE_BUILD_TYPE=Release` 配置，确认 `find_package` 命中系统 PCL 1.14，禁止混用 Debug/Release 或其它 PCL 版本。

## 验证矩阵

- 五个必需文件存在且不为空，无占位文本。
- 所有 C++/CMake 生成文件为 ASCII；无 `argc`、`argv`、中文或 C++20+ 语法。
- 头文件只有一个顶层类；枚举和结构嵌套；所有操作函数声明为 `static`。
- 每个静态函数有独立完整 Doxygen，覆盖所有参数及返回值。
- `main()` 包含硬编码 `res/`、`out/`，只调用一个高层静态入口。
- 参数字段、结果字段、模式、错误码和四个 PCL 组件完整。
- Release 编译静态库、示例程序和测试，CTest 覆盖错误码 1–3 与三种成功模式。
- 成功矩阵/指标有限，RMSE 与 fitness 一致，输出点云开关有效，输入点云未被修改。

缺少 PCL 1.14 时仍运行静态检查，但最终必须明确说明真实编译与运行测试未完成。
