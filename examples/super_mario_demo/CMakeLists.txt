add_executable(super_mario_demo
    main.cpp
)

target_link_libraries(super_mario_demo
    PRIVATE
        GameGraphicsItem::GameGraphicsItem
        Qt${QT_VERSION_MAJOR}::Widgets
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(super_mario_demo PRIVATE -Wall -Wextra)
endif()
