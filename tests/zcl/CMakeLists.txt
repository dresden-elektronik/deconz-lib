add_executable(01_integer_stream 01_integer_stream.cpp)

target_link_libraries(01_integer_stream PRIVATE Catch2::Catch2WithMain deCONZLib Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Gui)

add_test(NAME 01_integer_stream COMMAND 01_integer_stream)
