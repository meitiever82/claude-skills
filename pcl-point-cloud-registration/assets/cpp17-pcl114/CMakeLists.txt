cmake_minimum_required(VERSION 3.13)

project(PCLPointCloudRegistrationSkill LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PCL 1.14 REQUIRED COMPONENTS
  io
  features
  registration
  filters
)

add_library(PCLPointCloudRegistrationSkill STATIC
  pcl_point_cloud_registration_skill.cpp
  pcl_point_cloud_registration_skill.h
)

target_include_directories(PCLPointCloudRegistrationSkill
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${PCL_INCLUDE_DIRS}
)

target_link_directories(PCLPointCloudRegistrationSkill
  PUBLIC
    ${PCL_LIBRARY_DIRS}
)

add_definitions(${PCL_DEFINITIONS})

target_link_libraries(PCLPointCloudRegistrationSkill
  PUBLIC
    ${PCL_LIBRARIES}
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(PCLPointCloudRegistrationSkill PRIVATE -Wall -Wextra)
endif()

add_executable(PCLPointCloudRegistrationExample main.cpp)
target_link_libraries(PCLPointCloudRegistrationExample
  PRIVATE
    PCLPointCloudRegistrationSkill
)

include(CTest)
if(BUILD_TESTING)
  add_executable(PCLPointCloudRegistrationSkillSmokeTest
    tests/registration_skill_smoke_test.cpp
  )
  target_link_libraries(PCLPointCloudRegistrationSkillSmokeTest
    PRIVATE
      PCLPointCloudRegistrationSkill
  )
  add_test(
    NAME PCLPointCloudRegistrationSkillSmokeTest
    COMMAND PCLPointCloudRegistrationSkillSmokeTest
  )
endif()
