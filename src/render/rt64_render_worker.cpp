//
// RT64
//

#include "rt64_render_worker.h"

#if defined(__ORBIS__)
#include <chrono>
#include <ctime>
#include <sys/resource.h>

// Same dual-channel trace as rt64_vulkan.cpp / rt64_workload_queue.cpp.
extern "C" void rt64_trace_line(const char* fmt, ...);

namespace {
    inline uint64_t rw_wall_ns() {
        using namespace std::chrono;
        return (uint64_t)duration_cast<nanoseconds>(
            steady_clock::now().time_since_epoch()).count();
    }

    // Per-thread CPU time. getrusage(RUSAGE_THREAD) is the source the boot
    // [clocktest] probe validates; the clock_gettime thread-CPU id disagrees
    // between the SDK header (3) and the FreeBSD kernel (14).
    inline uint64_t rw_cpu_ns() {
        struct rusage ru;
        if (getrusage(RUSAGE_THREAD, &ru) == 0) {
            return ((uint64_t)ru.ru_utime.tv_sec + (uint64_t)ru.ru_stime.tv_sec) * 1000000000ull +
                   ((uint64_t)ru.ru_utime.tv_usec + (uint64_t)ru.ru_stime.tv_usec) * 1000ull;
        }
        return 0;
    }
}
#endif

namespace RT64 {
    // RenderWorker

    RenderWorker::RenderWorker(RenderDevice *device, const std::string &name, RenderCommandListType commandListType) {
        assert(device != nullptr);

        this->device = device;
        this->name = name;

        commandQueue = device->createCommandQueue(commandListType);
        commandList = commandQueue->createCommandList(commandListType);
        commandFence = device->createCommandFence();
    }

    RenderWorker::~RenderWorker() { }

    void RenderWorker::execute() {
        commandQueue->executeCommandLists(commandList.get(), commandFence.get());
    }

    void RenderWorker::wait() {
        commandQueue->waitForCommandFence(commandFence.get());
    }

    // RenderWorkerExecution

    RenderWorkerExecution::RenderWorkerExecution(RenderWorker *worker) {
        assert(worker != nullptr);

        this->worker = worker;
#if defined(__ORBIS__)
        wallStartNs = rw_wall_ns();
        cpuStartNs = rw_cpu_ns();
#endif
        worker->commandList->begin();
    }

    RenderWorkerExecution::~RenderWorkerExecution() {
        worker->commandList->end();
#if defined(__ORBIS__)
        // Passo 2b: Begin->End (recording), submit, GPU-fence wait, and the CPU
        // time this thread actually burned across the whole execution.
        // wall >> cpu means the thread was blocked on the fence; wall ~= cpu
        // means it was computing (or the driver was spinning in userspace).
        const uint64_t t_end = rw_wall_ns();
        worker->execute();
        const uint64_t t_submitted = rw_wall_ns();
        worker->wait();
        const uint64_t t_done = rw_wall_ns();
        const uint64_t cpu_done = rw_cpu_ns();
        rt64_trace_line("[wkr] name=%s begin_end=%.2fms submit=%.2fms wait=%.2fms "
                        "wall=%.2fms cpu=%.2fms",
                        worker->name.c_str(),
                        (double)(t_end - wallStartNs) / 1e6,
                        (double)(t_submitted - t_end) / 1e6,
                        (double)(t_done - t_submitted) / 1e6,
                        (double)(t_done - wallStartNs) / 1e6,
                        (double)(cpu_done - cpuStartNs) / 1e6);
#else
        worker->execute();
        worker->wait();
#endif
    }
};
