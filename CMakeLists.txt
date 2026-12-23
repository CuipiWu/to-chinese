cmake_minimum_required(VERSION 3.22)
project(to-chinese VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC OFF)
set(CMAKE_AUTOUIC OFF)

find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Widgets Network)

set(PROJECT_SOURCES
    src/main.cpp
    src/app/AppController.h
    src/app/AppController.cpp
    src/app/SingleInstanceIpc.h
    src/app/SingleInstanceIpc.cpp
    src/config/AppConfig.h
    src/config/ConfigManager.h
    src/config/ConfigManager.cpp
    src/capture/CaptureOverlay.h
    src/capture/CaptureOverlay.cpp
    src/capture/ScreenCaptureManager.h
    src/capture/ScreenCaptureManager.cpp
    src/ocr/ImagePreprocessor.h
    src/ocr/ImagePreprocessor.cpp
    src/ocr/OcrEngine.h
    src/ocr/OcrEngine.cpp
    src/ocr/TextCleaner.h
    src/ocr/TextCleaner.cpp
    src/translate/TranslateTypes.h
    src/translate/OfflineDict.h
    src/translate/OfflineDict.cpp
    src/translate/TranslationManager.h
    src/translate/TranslationManager.cpp
    src/clipboard/ClipboardWatcher.h
    src/clipboard/ClipboardWatcher.cpp
    src/ui/ThemeManager.h
    src/ui/ThemeManager.cpp
    src/ui/TrayIconManager.h
    src/ui/TrayIconManager.cpp
    src/ui/TranslationPopup.h
    src/ui/TranslationPopup.cpp
)

add_executable(to-chinese ${PROJECT_SOURCES})

target_include_directories(to-chinese PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_link_libraries(to-chinese PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
)

target_compile_definitions(to-chinese PRIVATE
    TO_CHINESE_VERSION="${PROJECT_VERSION}"
    TO_CHINESE_DATA_DIR="/usr/share/to-chinese"
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(to-chinese PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Installation rules (Linux / Ubuntu)
include(GNUInstallDirs)

install(TARGETS to-chinese
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES packaging/to-chinese.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)

install(FILES assets/icons/to-chinese.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
)

install(FILES assets/dict/en_zh_core.tsv
    DESTINATION ${CMAKE_INSTALL_DATADIR}/to-chinese/dict
)

install(FILES assets/config.example.toml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/to-chinese
)

install(PROGRAMS scripts/setup-gnome-shortcut.sh
    DESTINATION ${CMAKE_INSTALL_DATADIR}/to-chinese/scripts
)

# Bundle offline eng.traineddata into the .deb when staged by scripts/build-deb.sh
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/tessdata/eng.traineddata")
    message(STATUS "Bundling offline Tesseract data: assets/tessdata/eng.traineddata")
    install(FILES assets/tessdata/eng.traineddata
        DESTINATION ${CMAKE_INSTALL_DATADIR}/to-chinese/tessdata
    )
endif()

# CPack configuration for Ubuntu 24.04 .deb packaging
set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGE_NAME "to-chinese")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_CONTACT "to-chinese maintainer <maintainer@localhost>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Ultra-low-memory Ubuntu screen OCR and clipboard English-to-Chinese translator")
set(CPACK_PACKAGE_DESCRIPTION
    "A lightweight C++ / Qt6 Widgets screen capture OCR and selection-copy English-to-Chinese translator for Ubuntu 24.04 (X11). Supports multi-monitor mixed DPI, zero-disk-write OCR, GLM-4.7-Flash, free no-key APIs, local LLM, and offline fallback.")
set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "tesseract-ocr (>= 5.0)")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "tesseract-ocr-eng")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA
    "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian/postinst"
)

include(CPack)
