cmake_minimum_required(VERSION 3.16)

project(kio-computer)
set(PROJECT_VERSION "1.0.1")
set(PROJECT_VERSION_MAJOR 1)
set(PROJECT_VERSION_MINOR 0)
set(PROJECT_VERSION_PATCH 1)

set(QT_MIN_VERSION "6.6.0")
set(KF_MIN_VERSION "6.0.0")
set(KDE_COMPILERSETTINGS_LEVEL "5.82")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ECM ${KF_MIN_VERSION} REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH} ${CMAKE_CURRENT_SOURCE_DIR}/cmake)

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(FeatureSummary)

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Core)
find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS KIO CoreAddons Solid Config)
find_package(SharedMimeInfo REQUIRED)

kcoreaddons_add_plugin(kio_computer SOURCES computer.cpp INSTALL_NAMESPACE "kf6/kio")
target_link_libraries(kio_computer KF6::KIOCore KF6::Solid KF6::ConfigCore)
set_target_properties(kio_computer PROPERTIES OUTPUT_NAME "computer")

# Registers "inode/directory-network-share" (comment "Network Share") so that
# Dolphin's View > Group By > Type can tell mounted network shares apart from
# plain local folders.
install(FILES computer-mimetypes.xml DESTINATION ${KDE_INSTALL_MIMEDIR})
update_xdg_mimetypes(${KDE_INSTALL_MIMEDIR})

feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)
