# Unit Testing Framework

This directory contains unit tests for the media server project using Google Test (GTest) framework.

## Prerequisites

Before running the tests, make sure you have built GTest:

```bash
cd /mnt/sdb/work/01_media/05_media_server/bin
./run.sh build_3rd gtest
```

## Building the Tests

```bash
cd /mnt/sdb/work/01_media/05_media_server/src/objs
cmake -G "Unix Makefiles" ..
make unit_tests
```

## Running the Tests

```bash
cd /mnt/sdb/work/01_media/05_media_server/src/objs
./unit_tests
```

## Test Structure

- `test_main.cpp` - Main entry point for GTest
- `test_utils.cpp` - Tests for utility functions
- `CMakeLists.txt` - CMake configuration for building tests

## Adding New Tests

1. Create a new test file (e.g., `test_module.cpp`)
2. Add test cases using GTest macros:
   ```cpp
   #include <gtest/gtest.h>
   
   TEST(ModuleTest, TestFunction) {
       EXPECT_EQ(expected, actual);
   }
   ```
3. Add the test file to `TEST_SOURCES` in `CMakeLists.txt`
4. Rebuild and run tests

## GTest Documentation

For more information about GTest, visit: https://google.github.io/googletest/
