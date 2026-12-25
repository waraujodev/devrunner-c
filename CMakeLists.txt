cmake_minimum_required(VERSION 3.22)
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/versao.txt" versao LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/versao.txt")
project(DevRunnerc VERSION ${versao} LANGUAGES CXX)
find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Sql Network)
qt_standard_project_setup()
qt_add_executable(DevRunnerc WIN32 src/main.cpp src/processo.cpp src/banco.cpp src/backup.cpp assets/icone.rc)
set_source_files_properties(assets/icone.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.ico")
set_source_files_properties(assets/icone.rc PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/assets")
qt_add_resources(DevRunnerc visual PREFIX "/" FILES assets/tema.qss assets/codicons/codicon.ttf assets/icon.png)
install(FILES assets/codicons/LICENSE DESTINATION licenses/codicons)
target_compile_features(DevRunnerc PRIVATE cxx_std_20)
target_compile_definitions(DevRunnerc PRIVATE DEVRUNNER_VERSAO="${PROJECT_VERSION}")
target_compile_options(DevRunnerc PRIVATE /utf-8 /W4)
target_compile_definitions(DevRunnerc PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
target_link_libraries(DevRunnerc PRIVATE Qt6::Widgets Qt6::Sql Qt6::Network)
install(TARGETS DevRunnerc RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
qt_generate_deploy_app_script(TARGET DevRunnerc OUTPUT_SCRIPT deploy_script NO_COMPILER_RUNTIME)
install(SCRIPT ${deploy_script})
include(InstallRequiredSystemLibraries)
set(CPACK_GENERATOR "ZIP")
include(CPack)

add_executable(gerar_portatil EXCLUDE_FROM_ALL src/gerar_portatil.cpp)
add_executable(iniciador WIN32 EXCLUDE_FROM_ALL src/iniciador.cpp assets/icone.rc)
foreach(alvo IN ITEMS gerar_portatil iniciador)
    target_compile_features(${alvo} PRIVATE cxx_std_20)
    target_compile_options(${alvo} PRIVATE /utf-8 /W4)
    target_compile_definitions(${alvo} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
    target_link_libraries(${alvo} PRIVATE cabinet)
    set_property(TARGET ${alvo} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endforeach()
set(pasta_portatil "${CMAKE_CURRENT_BINARY_DIR}/pacote-$<CONFIG>")
set(exe_portatil "${CMAKE_CURRENT_SOURCE_DIR}/out/DevRunnerc-${PROJECT_VERSION}-portable.exe")
add_custom_target(portable
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${pasta_portatil}"
    COMMAND ${CMAKE_COMMAND} --install "${CMAKE_CURRENT_BINARY_DIR}" --config $<CONFIG> --prefix "${pasta_portatil}"
    COMMAND gerar_portatil "$<TARGET_FILE:iniciador>" "${pasta_portatil}" "${exe_portatil}"
    DEPENDS DevRunnerc iniciador gerar_portatil
    VERBATIM
)

set(exe_instalador "${CMAKE_CURRENT_SOURCE_DIR}/out/DevRunnerc-${PROJECT_VERSION}-setup.exe")
add_custom_target(instalador
    COMMAND ${CMAKE_COMMAND} "-DPASTA=${pasta_portatil}" "-DDESTINO=${exe_instalador}"
            "-DVERSAO=${PROJECT_VERSION}" "-DRAIZ=${CMAKE_CURRENT_SOURCE_DIR}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/installer/gerar.cmake"
    DEPENDS portable
    VERBATIM
)
