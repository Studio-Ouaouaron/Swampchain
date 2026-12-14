#include "vmem.h"

#if defined(_WIN32)
    #define WIN32_LEAN_AND_MEAN
    #define NOMINMAX
    #include <windows.h>
#else
    #include <sys/mman.h>
    #include <unistd.h>
#endif

namespace swamp::vmem {

#if defined(_WIN32)

    std::size_t page_size() {
        static const std::size_t size = [] {
            SYSTEM_INFO info;
            GetSystemInfo(&info);
            return static_cast<std::size_t>(info.dwPageSize);
        }();
        return size;
    }

    void* reserve(std::size_t size) {
        return VirtualAlloc(nullptr, size, MEM_RESERVE, PAGE_NOACCESS);
    }

    bool commit(void* ptr, std::size_t size) {
        return VirtualAlloc(ptr, size, MEM_COMMIT, PAGE_READWRITE) != nullptr;
    }

    void decommit(void* ptr, std::size_t size) {
        VirtualFree(ptr, size, MEM_DECOMMIT);
    }

    void release(void* ptr, std::size_t /*size*/) {
        VirtualFree(ptr, 0, MEM_RELEASE);  // size must be 0 with MEM_RELEASE
    }

#else  // Linux / POSIX

    std::size_t page_size() {
        static const auto size = static_cast<std::size_t>(sysconf(_SC_PAGESIZE));
        return size;
    }

    void* reserve(std::size_t size) {
        void* p = mmap(nullptr, size, PROT_NONE,
                       MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        return p == MAP_FAILED ? nullptr : p;
    }

    bool commit(void* ptr, std::size_t size) {
        return mprotect(ptr, size, PROT_READ | PROT_WRITE) == 0;
    }

    void decommit(void* ptr, std::size_t size) {
        madvise(ptr, size, MADV_DONTNEED);   // drop physical pages (reads back as zero)
        mprotect(ptr, size, PROT_NONE);      // fault on access again, like Windows
    }

    void release(void* ptr, std::size_t size) {
        munmap(ptr, size);
    }

#endif

}  // namespace swamp::vmem