#ifndef CHESS_TEST_FRAMEWORK_H
#define CHESS_TEST_FRAMEWORK_H

#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace chess_test {

// Holds a single named test function.
struct TestCase {
    std::string name;
    std::function<void()> fn;
};

// Returns the global list of registered test cases.
inline std::vector<TestCase>& get_tests() {
    static std::vector<TestCase> tests;
    return tests;
}

// Tracks how many CHECK assertions failed during the currently running test.
inline int& current_test_failures() {
    static int failures = 0;
    return failures;
}

// Indicates whether --deep was passed on the command line (for depth-4 perft tests).
inline bool& deep_mode() {
    static bool enabled = false;
    return enabled;
}

// Registers a test function at static initialization time.
struct TestRegistrar {
    // Adds the named test to the global test registry.
    TestRegistrar(const std::string& name, std::function<void()> fn) {
        get_tests().push_back(TestCase{name, std::move(fn)});
    }
};

// Records a failure and prints the file and line number if 'condition' is false.
#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition)) {                                                     \
            ++chess_test::current_test_failures();                            \
            std::cerr << "  CHECK failed at " << __FILE__ << ":" << __LINE__    \
                      << " -> " << #condition << '\n';                          \
        }                                                                       \
    } while (false)

// Declares and registers a test case with the exact given name.
#define TEST(test_name)                                                         \
    static void test_##test_name();                                             \
    namespace {                                                                 \
    chess_test::TestRegistrar registrar_##test_name(#test_name, test_##test_name); \
    }                                                                           \
    static void test_##test_name()

// Runs all registered tests and returns 0 if all pass, or 1 if any fail.
inline int run_all_tests(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--deep") {
            deep_mode() = true;
        }
    }

    int passed = 0;
    int failed = 0;

    for (const TestCase& tc : get_tests()) {
        current_test_failures() = 0;
        try {
            tc.fn();
        } catch (const std::exception& ex) {
            ++current_test_failures();
            std::cerr << "  Uncaught exception in " << tc.name << ": " << ex.what() << '\n';
        } catch (...) {
            ++current_test_failures();
            std::cerr << "  Uncaught unknown exception in " << tc.name << '\n';
        }

        if (current_test_failures() == 0) {
            std::cout << "PASS: " << tc.name << '\n';
            ++passed;
        } else {
            std::cout << "FAIL: " << tc.name << '\n';
            ++failed;
        }
    }

    std::cout << passed << " passed, " << failed << " failed\n";
    return (failed == 0) ? 0 : 1;
}

}  // namespace chess_test

#endif  // CHESS_TEST_FRAMEWORK_H
