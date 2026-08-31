# 输出契约

## 固定环境

- C++ 标准：C++17（PCL 1.14 最低要求 C++14）；避免 C++20 及更新语法。
- PCL 版本：1.14。
- CMake 组件：`io`、`features`、`registration`、`filters`，链接结果对应
  `pcl_io`、`pcl_features`、`pcl_registration`、`pcl_filters` 及传递依赖。
- 点类型：`pcl::PointXYZ`。
- 变换方向：source 到 target。
- 变换格式：`Eigen::Matrix4f` 的 4x4 齐次矩阵。

## 必需文件

- `main.cpp`：硬编码 `res/` 输入与 `out/` 输出路径，只调用一个高层静态入口。
- `pcl_point_cloud_registration_skill.h`：唯一顶层类及其嵌套公共类型、静态接口。
- `pcl_point_cloud_registration_skill.cpp`：全部静态成员实现，不定义自由处理函数。
- `CMakeLists.txt`：精确 C++17 / PCL 1.14 构建配置。
- `tests/registration_skill_smoke_test.cpp`：三模式、错误码、指标与输出开关测试。

固定文件名不得漂移。命名空间可以适配现有项目，但顶层类名必须为
`PCLPointCloudRegistrationSkill`。

## 唯一顶层类

头文件只定义一个顶层类。枚举、参数结构和返回结构必须作为该类的 `public` 嵌套类型，
以同时满足结构体契约和单一类架构。类不可实例化；所有功能入口和独立步骤均为静态成员函数。

## 配准模式与错误码

`RegistrationMode` 固定值：`kCoarseOnly = 0`、`kFineOnly = 1`、
`kCoarseAndFine = 2`。

| 值 | 枚举 | 含义 |
|---:|---|---|
| 0 | `kSuccess` | 成功 |
| 1 | `kFileReadFailure` | 文件读取失败、格式不支持或文件输出失败 |
| 2 | `kEmptyPointCloud` | 空指针、空点云，或清理/降采样后为空 |
| 3 | `kInvalidParameter` | 参数或模式非法 |
| 4 | `kCoarseRegistrationFailure` | 法线、特征、粗配准或仅粗模式评估失败 |
| 5 | `kIcpRegistrationFailure` | ICP 或含精配准模式的最终评估失败 |

不得使用 `-1`、异常或进程崩溃替代固定错误码。

## RegistrationSkillParams

每个字段的英文 Doxygen 必须明确写出类型、默认值和约束。

| 字段 | 类型 | 默认值 | 约束 |
|---|---|---:|---|
| `mode` | `RegistrationMode` | `kCoarseAndFine` | 有效枚举值 |
| `voxel_leaf_size` | `float` | `0.05f` | 有限且大于 0 |
| `normal_radius` | `float` | `0.10f` | 使用粗配准时有限且大于 0 |
| `fpfh_radius` | `float` | `0.25f` | 使用粗配准时有限且大于 `normal_radius` |
| `ransac_number_of_samples` | `int` | `3` | 使用粗配准时不小于 3 |
| `ransac_min_sample_distance` | `float` | `0.05f` | 使用粗配准时有限且大于 0 |
| `ransac_correspondence_randomness` | `int` | `5` | 使用粗配准时大于 0 |
| `ransac_max_correspondence_distance` | `float` | `0.15f` | 使用粗配准时有限且大于 0 |
| `ransac_max_iterations` | `int` | `500` | 使用粗配准时大于 0 |
| `icp_max_correspondence_distance` | `float` | `0.10f` | 使用精配准时有限且大于 0 |
| `icp_max_iterations` | `int` | `50` | 使用精配准时大于 0 |
| `icp_transformation_epsilon` | `double` | `1e-8` | 使用精配准时有限且不小于 0 |
| `icp_euclidean_fitness_epsilon` | `double` | `1e-6` | 使用精配准时有限且不小于 0 |
| `evaluation_max_correspondence_distance` | `float` | `0.10f` | 有限且大于 0 |
| `output_aligned_cloud` | `bool` | `true` | `true` 或 `false` |

距离默认值按米制点云设置。若本地证据表明单位为毫米或其他单位，所有距离参数必须按同一
尺度调整并在交付结果中说明，禁止只改单个阈值。

## RegistrationSkillResult

嵌套结构必须包含以下精确字段：

```cpp
bool success;
int error_code;
Eigen::Matrix4f transform;
double fitness_score;
double rmse;
pcl::PointCloud<pcl::PointXYZ>::Ptr source_aligned;
std::string message;
```

失败结果使用单位矩阵、正无穷指标、空 `source_aligned` 和非空英文 `message`。成功结果
的矩阵与指标必须有限，`fitness_score` 为接受阈值内最近邻平方距离的均值，
`rmse = sqrt(fitness_score)`。

## 输入、处理与输出

- 路径入口支持大小写不敏感的 `.pcd` 与 `.ply`；其他格式返回错误码 1。
- 内存入口接受 `PointCloud<PointXYZ>::ConstPtr`/`Ptr`，不得原地修改调用方数据。
- 统一执行无效点清理和体素降采样；仅粗、仅精、完整流水线分别执行相关阶段。
- 完整模式将粗配准矩阵作为 ICP 初始矩阵；ICP 的最终矩阵不可再次手工相乘。
- 评估使用最终矩阵、降采样 source 和 target，且只统计指定最大距离内的最近邻对应。
- 返回点云将最终矩阵应用到清理后的原分辨率 source。
- `output_aligned_cloud=false` 时 `source_aligned` 必须为空。
- 所有公开高层入口必须捕获异常并填充 `success=false`、错误码和英文消息。
