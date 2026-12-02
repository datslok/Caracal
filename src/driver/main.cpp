#include "driver/run.h"

#include <llvm/Support/ManagedStatic.h>

#include <cstdio>
#include <string_view>
#include <vector>

// caracal: everything happens in runCaracal, so tests can run it whole; main only prints.
int main(int argumentCount, char** arguments) {
    // Stops LLVM's thread pool, which lld links with, before the program exits: on Windows its threads are already
    // gone when LLVM's library is unloaded, and waiting for them there hangs the exit.
    const llvm::llvm_shutdown_obj stopLlvm;
    std::vector<std::string_view> words(arguments + 1, arguments + argumentCount);
    driver::RunResult result = driver::runCaracal(words);
    std::fputs(result.output.c_str(), stdout);
    std::fputs(result.errors.c_str(), stderr);
    return result.exitCode;
}
