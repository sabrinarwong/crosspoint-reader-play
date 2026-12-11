add_executable(ReadingPetTest
  ReadingPetTest.cpp
  ${REPO_ROOT}/src/util/ReadingPet.cpp
)

target_include_directories(ReadingPetTest PRIVATE
  ${REPO_ROOT}/src
  ${REPO_ROOT}/lib/I18n
)

target_link_libraries(ReadingPetTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(ReadingPetTest)
