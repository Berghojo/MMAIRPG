#pragma once
#include <chrono>
#include <string>
#include <vector>

namespace mm {

/** CPU section timer: accumulates per frame, exponentially smoothed for display. */
class CpuProfiler {
public:
    void beginFrame() {
        for (auto& s : sections_) s.frameMs = 0;
    }
    void add(const char* name, double ms) {
        for (auto& s : sections_)
            if (s.name == name) {
                s.frameMs += ms;
                return;
            }
        sections_.push_back({name, ms, ms});
    }
    void endFrame() {
        for (auto& s : sections_) s.smoothMs = s.smoothMs * 0.9 + s.frameMs * 0.1;
    }
    struct Section {
        std::string name;
        double frameMs, smoothMs;
    };
    const std::vector<Section>& sections() const { return sections_; }

private:
    std::vector<Section> sections_;
};

struct CpuScope {
    CpuProfiler& p;
    const char* name;
    std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
    CpuScope(CpuProfiler& prof, const char* n) : p(prof), name(n) {}
    ~CpuScope() { p.add(name, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()); }
};

}  // namespace mm
