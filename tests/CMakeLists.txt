add_executable(test_gamegraphicsitem
    test_gamegraphicsitem.cpp
)

target_link_libraries(test_gamegraphicsitem
    PRIVATE
        GameGraphicsItem::GameGraphicsItem
        Qt${QT_VERSION_MAJOR}::Test
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_gamegraphicsitem PRIVATE -Wall -Wextra)
endif()

add_test(NAME test_gamegraphicsitem COMMAND test_gamegraphicsitem)
set_tests_properties(test_gamegraphicsitem PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
