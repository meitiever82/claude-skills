#!/usr/bin/env python3
"""深度校验 PCL 点云配准 Skill 及其生成目录。"""

from __future__ import print_function

import argparse
import json
import re
import sys
from pathlib import Path


SKILL_NAME = "pcl-point-cloud-registration"
TEXT_SUFFIXES = {".md", ".yaml", ".yml", ".py", ".h", ".cpp", ".txt"}
CPP_FILES = (
    "main.cpp",
    "pcl_point_cloud_registration_skill.h",
    "pcl_point_cloud_registration_skill.cpp",
    "CMakeLists.txt",
    "tests/registration_skill_smoke_test.cpp",
)


def add_error(errors, message):
    """记录一个校验错误。"""
    errors.append(message)


def read_utf8(path, errors):
    """严格按 UTF-8 读取文件。"""
    try:
        return path.read_text(encoding="utf-8")
    except (OSError, UnicodeError) as exception:
        add_error(errors, "无法按 UTF-8 读取 {}：{}".format(path, exception))
        return ""


def require_file(path, errors):
    """检查文件存在且非空。"""
    if not path.is_file():
        add_error(errors, "缺少必需文件：{}".format(path))
        return False
    if path.stat().st_size == 0:
        add_error(errors, "必需文件为空：{}".format(path))
        return False
    return True


def require_tokens(text, tokens, label, errors):
    """检查文本包含全部固定标记。"""
    for token in tokens:
        if token not in text:
            add_error(errors, "{} 缺少契约标记：{}".format(label, token))


def validate_frontmatter(skill_md, errors):
    """验证 Skill frontmatter。"""
    match = re.match(r"^---\r?\n(.*?)\r?\n---", skill_md, re.DOTALL)
    if not match:
        add_error(errors, "SKILL.md frontmatter 格式非法。")
        return
    frontmatter = match.group(1)
    name_match = re.search(r"^name:\s*([^\r\n]+)$", frontmatter, re.MULTILINE)
    description_match = re.search(
        r"^description:\s*([^\r\n]+)$", frontmatter, re.MULTILINE
    )
    if not name_match or name_match.group(1).strip() != SKILL_NAME:
        add_error(errors, "SKILL.md name 必须为 {}。".format(SKILL_NAME))
    if not description_match or len(description_match.group(1).strip()) < 40:
        add_error(errors, "SKILL.md description 缺失或触发描述过短。")
    keys = re.findall(r"^([a-zA-Z][a-zA-Z0-9_-]*):", frontmatter, re.MULTILINE)
    if set(keys) != {"name", "description"}:
        add_error(errors, "SKILL.md frontmatter 只能包含 name 和 description。")


def extract_parameter_names(parameter_text):
    """从本模板的简单 C++ 声明中提取参数名。"""
    names = []
    for parameter in parameter_text.split(","):
        normalized = re.sub(r"\s+", " ", parameter.strip())
        if not normalized or normalized == "void":
            continue
        match = re.search(r"([A-Za-z_][A-Za-z0-9_]*)\s*$", normalized)
        if match:
            names.append(match.group(1))
    return names


def validate_doxygen(header, label, errors):
    """检查每个静态函数均有完整且覆盖参数的 Doxygen。"""
    declarations = list(
        re.finditer(
            r"static\s+[A-Za-z_:<>]+\s+([A-Za-z_][A-Za-z0-9_]*)\s*"
            r"\((.*?)\)\s*;",
            header,
            re.DOTALL,
        )
    )
    if not declarations:
        add_error(errors, "{} 未发现静态函数声明。".format(label))
        return

    for declaration in declarations:
        function_name = declaration.group(1)
        prefix = header[: declaration.start()]
        comment_start = prefix.rfind("/**")
        comment_end = prefix.rfind("*/")
        if comment_start < 0 or comment_end < comment_start:
            add_error(errors, "{} 的 {} 缺少独立 Doxygen。".format(label, function_name))
            continue
        if prefix[comment_end + 2 :].strip():
            add_error(errors, "{} 的 {} 前不是直接 Doxygen。".format(label, function_name))
            continue
        comment = prefix[comment_start : comment_end + 2]
        if "@brief" not in comment or "@return" not in comment:
            add_error(errors, "{} 的 {} 缺少 @brief 或 @return。".format(label, function_name))
        for parameter_name in extract_parameter_names(declaration.group(2)):
            parameter_pattern = r"@param\[(?:in|out|in,out)\]\s+{}\b".format(
                re.escape(parameter_name)
            )
            if not re.search(parameter_pattern, comment):
                add_error(
                    errors,
                    "{} 的 {} 未完整注释参数 {}。".format(
                        label, function_name, parameter_name
                    ),
                )


def validate_ascii_files(directory, errors):
    """检查生成代码、注释和字符串均为英文 ASCII。"""
    for relative_path in CPP_FILES:
        path = directory / relative_path
        if not path.is_file():
            continue
        content = read_utf8(path, errors)
        if any(ord(character) > 127 for character in content):
            add_error(errors, "生成代码包含非 ASCII 字符：{}".format(path))


def validate_main(main_text, label, errors):
    """验证硬编码路径和单层主函数入口。"""
    require_tokens(
        main_text,
        ["int main()", '"res/', '"out/', "RunFromFiles", '"ERROR: "'],
        label,
        errors,
    )
    if re.search(r"\b(?:argc|argv)\b", main_text):
        add_error(errors, "{} 禁止使用 argc 或 argv。".format(label))
    if re.search(r"\b(?:for|while|switch)\s*\(", main_text):
        add_error(errors, "{} 包含复杂循环或分支。".format(label))
    high_level_calls = re.findall(r"RegistrationSkill::[A-Za-z_][A-Za-z0-9_]*\s*\(", main_text)
    if len(high_level_calls) != 1:
        add_error(errors, "{} 必须只调用一个类静态高层函数。".format(label))


def validate_cpp_directory(directory, errors):
    """验证生成目录满足完整 C++ 契约。"""
    paths = {relative: directory / relative for relative in CPP_FILES}
    for path in paths.values():
        require_file(path, errors)

    texts = {
        relative: read_utf8(path, errors) if path.is_file() else ""
        for relative, path in paths.items()
    }
    header = texts["pcl_point_cloud_registration_skill.h"]
    source = texts["pcl_point_cloud_registration_skill.cpp"]
    cmake = texts["CMakeLists.txt"]
    test = texts["tests/registration_skill_smoke_test.cpp"]
    main_text = texts["main.cpp"]

    validate_ascii_files(directory, errors)
    validate_main(main_text, str(paths["main.cpp"]), errors)

    require_tokens(
        header,
        [
            "class PCLPointCloudRegistrationSkill",
            "enum class RegistrationMode",
            "struct RegistrationSkillParams",
            "struct RegistrationSkillResult",
            "bool success;",
            "int error_code;",
            "Eigen::Matrix4f transform;",
            "double fitness_score;",
            "double rmse;",
            "pcl::PointCloud<pcl::PointXYZ>::Ptr source_aligned;",
            "std::string message;",
            "bool output_aligned_cloud;",
            "float evaluation_max_correspondence_distance;",
            "PCLPointCloudRegistrationSkill() = delete;",
            "kSuccess = 0",
            "kFileReadFailure = 1",
            "kEmptyPointCloud = 2",
            "kInvalidParameter = 3",
            "kCoarseRegistrationFailure = 4",
            "kIcpRegistrationFailure = 5",
        ],
        str(paths["pcl_point_cloud_registration_skill.h"]),
        errors,
    )
    required_static_functions = [
        "RunFromFiles",
        "RegisterFromFiles",
        "RegisterFromClouds",
        "ValidateParameters",
        "LoadPointCloud",
        "SavePointCloud",
        "RemoveInvalidPoints",
        "DownsamplePointCloud",
        "EstimateNormals",
        "ComputeFpfhFeatures",
        "PerformCoarseRegistration",
        "PerformFineRegistration",
        "EvaluateRegistration",
        "TransformSourceCloud",
    ]
    for function_name in required_static_functions:
        if not re.search(r"static\s+bool\s+{}\s*\(".format(function_name), header):
            add_error(errors, "头文件缺少静态步骤：{}".format(function_name))

    top_level_classes = re.findall(r"^class\s+[A-Za-z_]", header, re.MULTILINE)
    if len(top_level_classes) != 1:
        add_error(errors, "头文件必须只定义一个顶层类。")
    if "namespace {" in header or "namespace {" in source:
        add_error(errors, "核心头文件和实现文件禁止匿名命名空间自由处理函数。")
    validate_doxygen(header, str(paths["pcl_point_cloud_registration_skill.h"]), errors)

    require_tokens(
        source,
        [
            "loadPCDFile",
            "loadPLYFile",
            "savePCDFileBinary",
            "savePLYFileBinary",
            "removeNaNFromPointCloud",
            "VoxelGrid",
            "NormalEstimation",
            "FPFHEstimation",
            "SampleConsensusInitialAlignment",
            "IterativeClosestPoint",
            "nearestKSearch",
            "transformPointCloud",
            "IsValidHomogeneousTransform",
            "input_copy.is_dense = false",
            "catch (...)",
        ],
        str(paths["pcl_point_cloud_registration_skill.cpp"]),
        errors,
    )
    require_tokens(
        cmake,
        [
            "CMAKE_CXX_STANDARD 11",
            "CMAKE_CXX_STANDARD_REQUIRED ON",
            "CMAKE_CXX_EXTENSIONS OFF",
            "PCL 1.11.1 EXACT REQUIRED",
            "io",
            "features",
            "registration",
            "filters",
            "PCLPointCloudRegistrationExample",
            "PCLPointCloudRegistrationSkillSmokeTest",
        ],
        str(paths["CMakeLists.txt"]),
        errors,
    )
    require_tokens(
        test,
        [
            "RegistrationMode::kCoarseOnly",
            "RegistrationMode::kFineOnly",
            "RegistrationMode::kCoarseAndFine",
            "kFileReadFailure",
            "kEmptyPointCloud",
            "kInvalidParameter",
            "output_aligned_cloud = false",
            "result.rmse * result.rmse",
        ],
        str(paths["tests/registration_skill_smoke_test.cpp"]),
        errors,
    )

    combined = "\n".join(texts.values())
    forbidden_cpp_tokens = (
        "std::filesystem",
        "if constexpr",
        "std::optional",
        "std::make_unique",
        "auto [",
    )
    for token in forbidden_cpp_tokens:
        if token in combined:
            add_error(errors, "生成目录包含非 C++11 标记：{}".format(token))


def validate_skill_root(skill_root, errors):
    """验证 Skill 结构、元数据、引用和基线资产。"""
    required_paths = [
        skill_root / "SKILL.md",
        skill_root / "agents" / "openai.yaml",
        skill_root / "references" / "code-generation-standard.md",
        skill_root / "references" / "output-contract.md",
        skill_root / "references" / "workflow-and-validation.md",
        skill_root / "scripts" / "validate_skill.py",
    ]
    for path in required_paths:
        require_file(path, errors)

    skill_path = skill_root / "SKILL.md"
    skill_md = read_utf8(skill_path, errors) if skill_path.is_file() else ""
    validate_frontmatter(skill_md, errors)
    require_tokens(
        skill_md,
        [
            "references/code-generation-standard.md",
            "references/output-contract.md",
            "references/workflow-and-validation.md",
            "assets/cpp11-pcl111",
            "scripts/validate_skill.py",
        ],
        str(skill_path),
        errors,
    )

    metadata_path = skill_root / "agents" / "openai.yaml"
    metadata = read_utf8(metadata_path, errors) if metadata_path.is_file() else ""
    require_tokens(
        metadata,
        [
            'display_name: "PCLPointCloudRegistrationSkill"',
            'short_description: "',
            "$pcl-point-cloud-registration",
        ],
        str(metadata_path),
        errors,
    )

    placeholder_tokens = ("[TO" + "DO", "\nTO" + "DO")
    for path in skill_root.rglob("*"):
        if path.is_file() and (
            path.suffix.lower() in TEXT_SUFFIXES or path.name == "SKILL.md"
        ):
            content = read_utf8(path, errors)
            if any(token in content for token in placeholder_tokens):
                add_error(errors, "发现未完成占位符：{}".format(path))

    validate_cpp_directory(skill_root / "assets" / "cpp11-pcl111", errors)


def parse_arguments():
    parser = argparse.ArgumentParser(
        description="校验 PCL 点云配准 Skill 包和生成目录。"
    )
    parser.add_argument(
        "--skill-root",
        type=Path,
        default=Path(__file__).resolve().parent.parent,
        help="Skill 根目录；默认从脚本位置自动推导。",
    )
    parser.add_argument(
        "--generated-dir",
        type=Path,
        help="可选：额外校验实际生成的 C++ 输出目录。",
    )
    parser.add_argument(
        "--json", action="store_true", help="输出机器可读 JSON 结果。"
    )
    return parser.parse_args()


def main():
    args = parse_arguments()
    errors = []
    validate_skill_root(args.skill_root.resolve(), errors)
    if args.generated_dir:
        validate_cpp_directory(args.generated_dir.resolve(), errors)

    result = {"success": not errors, "error_count": len(errors), "errors": errors}
    if args.json:
        print(json.dumps(result, ensure_ascii=False, indent=2))
    elif errors:
        print("Skill 校验失败，共 {} 项：".format(len(errors)))
        for error in errors:
            print("- {}".format(error))
    else:
        print("Skill 校验通过：结构、代码规范、参考资料和 C++ 模板均符合契约。")
    return 0 if not errors else 1


if __name__ == "__main__":
    sys.exit(main())
