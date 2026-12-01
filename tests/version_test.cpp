#include "test.h"

#include "driver/version.h"

#include <string>

TEST(theVersionLineNamesCaracalAndLlvm) {
    CHECK_EQUAL(driver::versionLine("0.1.0", 23, 1, 3), std::string("caracal 0.1.0 (LLVM 23.1.3)"));
}

// The LLVM named is the one running, read from LLVM itself, and the version CMake pins (rule 9).
TEST(theVersionIsCaracalsAndTheLinkedLlvms) {
    std::string text = driver::versionText();
    CHECK(text.starts_with("caracal "));
    CHECK(text.contains(" (LLVM 23.1."));
}
