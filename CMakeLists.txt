cmake_minimum_required(VERSION 3.19)
project(DocumentScanner LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets LinguistTools)
find_package(OpenCV REQUIRED)

qt_standard_project_setup()

qt_add_executable(DocumentScanner
    WIN32 MACOSX_BUNDLE
    src/main.cpp
    src/ui/mainwindow.cpp
    src/ui/mainwindow.h
    src/ui/mainwindow.ui
    resources/fonts.qrc

    # 👇 팀원들이 core 파일(.h/.cpp) 생성하면 아래 주석(#)을 풀어서 등록
    # src/core/detector.h
    # src/core/detector.cpp
    # src/core/enhancer.h
    # src/core/enhancer.cpp
)

# 폴더가 나뉘어도 #include "mainwindow.h", #include "detector.h" 처럼 짧게 부를 수 있게 설정
target_include_directories(DocumentScanner PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party
    ${OpenCV_INCLUDE_DIRS}
)

qt_add_translations(
    TARGETS DocumentScanner
    TS_FILES resources/DocumentScanner_ko_KR.ts
)

target_link_libraries(DocumentScanner
    PRIVATE
        Qt::Core
        Qt::Widgets
        ${OpenCV_LIBS}
)

# 발표 시연용 샘플 이미지(resources/samples)를 실행 파일(.exe) 옆으로 자동 복사
add_custom_command(TARGET DocumentScanner POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/samples
        $<TARGET_FILE_DIR:DocumentScanner>/samples
)

install(TARGETS DocumentScanner
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET DocumentScanner
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
