// 롬 폴더 확인 스레드
#include "libwatch.h"

#include <SDL.h>
#include <atomic>

#include "pegasus.h"

namespace {
SDL_Thread *gThread = nullptr;
std::atomic<bool> gCancel{false};
std::atomic<int> gState{(int)LibWatch::None};
std::atomic<int> gMs{0};
std::vector<std::string> gWatchRoots;  // 스레드가 도는 동안 바꾸지 않음
std::string gExpected;

int Worker(void *) {
    Uint32 t0 = SDL_GetTicks();
    std::string now = LibraryFolderSignature(gWatchRoots, &gCancel);
    gMs = (int)(SDL_GetTicks() - t0);
    if (!gCancel) gState = (int)(now == gExpected ? LibWatch::Same : LibWatch::Changed);
    return 0;
}
}  // namespace

void LibWatchStart(const std::vector<std::string> &roots, const std::string &expected) {
    LibWatchStop();
    gWatchRoots = roots;
    gExpected = expected;
    gCancel = false;
    gState = (int)LibWatch::Running;
    gThread = SDL_CreateThreadWithStackSize(Worker, "libwatch", 256 * 1024, nullptr);
    if (!gThread) Worker(nullptr);  // 스레드를 못 만들면 그 자리에서 확인
}

LibWatch LibWatchPoll() { return (LibWatch)gState.load(); }
int LibWatchMs() { return gMs; }

void LibWatchStop() {
    if (gThread) {
        gCancel = true;
        SDL_WaitThread(gThread, nullptr);
        gThread = nullptr;
    }
    gState = (int)LibWatch::None;
}

bool LibWatchPause() {
    bool was = LibWatchPoll() != LibWatch::None;
    LibWatchStop();
    return was;
}
void LibWatchResume() {
    std::vector<std::string> roots = gWatchRoots;
    std::string expected = gExpected;
    LibWatchStart(roots, expected);
}
