# 统一代码生成规范

## 架构硬约束

1. 核心程序由 `main.cpp`、一个 `.h` 和一个 `.cpp` 组成；CMake 与测试属于验证附件。
2. `.h` 只定义一个顶层类 `PCLPointCloudRegistrationSkill`，`.cpp` 不定义其他类。
3. 枚举、参数结构和返回结构全部嵌套在该类中，禁止增加顶层类型。
4. 类不可实例化，所有功能接口均为静态成员函数。
5. 加载、保存、清理、降采样、法线、特征、粗配准、ICP、评估、变换和流水线分别封装。
6. 禁止用匿名命名空间自由函数承载处理步骤，禁止全局可变状态和裸资源所有权。

## main 入口规范

- 必须声明为 `int main()`，禁止 `argc`、`argv` 和任何命令行解析。
- 输入输出路径直接在代码内设置，输入使用 `res/`，输出使用 `out/`。
- `main()` 只负责准备路径、参数、结果和错误消息，随后调用一个高层静态函数。
- 失败调用使用统一 `if (!ClassName::Function(...))` 形态，输出 `ERROR:` 并返回 1。

## 语言和文本规范

- 生成的 `.h`、`.cpp`、`main.cpp`、测试和 CMake 中，代码、注释、字符串与输出全部使用
  英文 ASCII，不允许出现中文或依赖源文件代码页的字符。
- Skill 自身的说明文档可以使用中文，便于 `/` 菜单和用户阅读。
- 命名清晰一致，不使用拼音、模糊缩写或与 PCL 概念冲突的别名。

## 头文件规范

- 头文件必须自包含并使用唯一 include guard；禁止 `using namespace`。
- 每个静态函数声明前必须有独立完整的 Doxygen 块。
- 每个 Doxygen 块必须包含 `@brief`、全部 `@param[in]`/`@param[out]` 或
  `@param[in,out]`，以及 `@return`。
- 每个参数字段必须用英文 Doxygen 写明类型、默认值和约束。
- `transform` 字段注释必须明确 `source-to-target` 与 `4x4 homogeneous matrix`。

## 实现规范

- `.cpp` 第一项 include 必须是对应头文件。
- 使用 C++17；结构化绑定、`std::optional`、`if constexpr`、`std::filesystem` 等 C++17 语法可用；避免 C++20 及更新特性，保持克制、不为炫技引入复杂模板。
- 输入智能指针先检查非空；PCL 输出对象使用智能指针管理；不得修改输入点云。
- 每个可能失败的步骤返回 `bool` 并写入非空英文 `error_message`。
- 公开流水线将步骤失败映射到固定 `RegistrationSkillResult::error_code`。
- 失败时矩阵保持单位阵、指标为正无穷、返回点云为空；不得传播异常。
- 所有矩阵、PCL 适应度和最终评估指标都检查有限性。
- 不用断言处理可恢复输入错误，不用日志全局状态替代返回结果。

## 构建规范

- CMake 固定 `CMAKE_CXX_STANDARD 17`、`CMAKE_CXX_STANDARD_REQUIRED ON` 和
  `CMAKE_CXX_EXTENSIONS OFF`。
- 使用 `find_package(PCL 1.14 REQUIRED COMPONENTS io features registration filters)`。
- 构建静态工具库、示例主程序和冒烟测试；不得下载依赖或隐式切换 PCL 版本。
