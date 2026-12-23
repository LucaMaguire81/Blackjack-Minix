# Model unit tests: build the hardware-independent model and its tests, then
# register them with CTest.

add_executable(blackjack_model_tests test_model.c)
target_link_libraries(blackjack_model_tests PRIVATE blackjack_model)

if(NOT MSVC)
    target_compile_options(blackjack_model_tests PRIVATE -Wall -Wextra -pedantic)
endif()

add_test(NAME model-tests COMMAND blackjack_model_tests)
