add_executable(01_numbers 01_numbers.cpp)

target_link_libraries(01_numbers PRIVATE Catch2::Catch2WithMain deCONZLib)

add_test(NAME 01_numbers COMMAND 01_numbers)
