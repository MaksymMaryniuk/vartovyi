cmake_minimum_required(VERSION 3.22)
project(vartovyi LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs highgui videoio dnn)
find_package(CURL REQUIRED)          # поза if(WIN32) — потрібен на всіх ОС

add_executable(vartovyi
    src/main.cpp
    src/Pipeline.cpp
    src/Simple.cpp
    src/Telegram.cpp                 # NEW: крок 7
)

target_link_libraries(vartovyi PRIVATE
    opencv_core opencv_imgproc opencv_imgcodecs
    opencv_highgui opencv_videoio opencv_dnn
    CURL::libcurl
)
target_compile_options(vartovyi PRIVATE -Wall -Wextra)

# nlohmann/json — header-only; на MSYS2 вже на include-шляху.
# Якщо компілятор його не бачить — розкоментуй:
# find_package(nlohmann_json CONFIG REQUIRED)
# target_link_libraries(vartovyi PRIVATE nlohmann_json::nlohmann_json)

if(WIN32)
    # 1) DLL імпортованих цілей (OpenCV, CURL) — автоматично
    add_custom_command(TARGET vartovyi POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_RUNTIME_DLLS:vartovyi> $<TARGET_FILE_DIR:vartovyi>
        COMMAND_EXPAND_LISTS)

     if(MINGW)
        get_filename_component(MINGW_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
        file(GLOB MINGW_RUNTIME_DLLS "${MINGW_BIN}/*.dll")
        add_custom_command(TARGET vartovyi POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    ${MINGW_RUNTIME_DLLS} $<TARGET_FILE_DIR:vartovyi>)

        # Копіюємо плагіни платформи Qt для OpenCV highgui
        get_filename_component(MINGW_ROOT "${MINGW_BIN}" DIRECTORY)
        if(EXISTS "${MINGW_ROOT}/share/qt6/plugins/platforms")
            add_custom_command(TARGET vartovyi POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_directory
                        "${MINGW_ROOT}/share/qt6/plugins/platforms"
                        "$<TARGET_FILE_DIR:vartovyi>/platforms")
        elseif(EXISTS "${MINGW_ROOT}/share/qt5/plugins/platforms")
            add_custom_command(TARGET vartovyi POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_directory
                        "${MINGW_ROOT}/share/qt5/plugins/platforms"
                        "$<TARGET_FILE_DIR:vartovyi>/platforms")
        endif()
    endif()
endif()