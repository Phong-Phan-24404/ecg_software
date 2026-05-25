cmake_minimum_required(VERSION 3.16)
project(ECGWSL LANGUAGES CXX)

option(ECG_ENABLE_VITIS_AI "Enable Vitis AI DPU xmodel runtime on Kria/KV260" OFF)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_AUTOUIC_SEARCH_PATHS
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

find_package(QT NAMES Qt5 Qt6 REQUIRED COMPONENTS Widgets SerialPort PrintSupport)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets SerialPort PrintSupport)

add_executable(ECGWSL
    src/main.cpp
    src/controllers.cpp
    src/controllers.h
    src/ecg_processor.cpp
    src/ecg_processor.h
    src/ecg_types.h
    src/sources.cpp
    src/sources.h
    src/strategies.cpp
    src/strategies.h
    src/views.cpp
    src/views.h
    src/ai/beat_preprocessor.cpp
    src/ai/beat_preprocessor.h
    src/ai/heartbeat_classifier.cpp
    src/ai/heartbeat_classifier.h
    src/ai_summary_dialog.cpp
    src/ai_summary_dialog.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mainwindow.ui
    ${CMAKE_CURRENT_SOURCE_DIR}/open_file.ui
    ${CMAKE_CURRENT_SOURCE_DIR}/options_first.ui
    ${CMAKE_CURRENT_SOURCE_DIR}/qcustomplot.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/qcustomplot.h
    ${CMAKE_CURRENT_SOURCE_DIR}/resources.qrc
)

target_include_directories(ECGWSL PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(ECGWSL PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::SerialPort
    Qt${QT_VERSION_MAJOR}::PrintSupport
)

if(ECG_ENABLE_VITIS_AI)
    target_compile_definitions(ECGWSL PRIVATE ECG_ENABLE_VITIS_AI=1)
    find_library(VART_RUNNER_LIBRARY NAMES vart-runner REQUIRED)
    find_library(XIR_LIBRARY NAMES xir REQUIRED)
    find_library(UNILOG_LIBRARY NAMES unilog)
    find_library(GLOG_LIBRARY NAMES glog)

    target_link_libraries(ECGWSL PRIVATE
        ${VART_RUNNER_LIBRARY}
        ${XIR_LIBRARY}
    )

    if(UNILOG_LIBRARY)
        target_link_libraries(ECGWSL PRIVATE ${UNILOG_LIBRARY})
    endif()

    if(GLOG_LIBRARY)
        target_link_libraries(ECGWSL PRIVATE ${GLOG_LIBRARY})
    endif()
endif()

add_custom_command(TARGET ECGWSL POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:ECGWSL>/models
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/models/ecg_1dcnn_2d_dpu.xmodel
            $<TARGET_FILE_DIR:ECGWSL>/models/ecg_1dcnn_2d_dpu.xmodel
)
