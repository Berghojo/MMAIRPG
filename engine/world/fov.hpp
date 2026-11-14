#pragma once
#include <cstdint>
#include <functional>
#include <vector>

namespace mm {

/** Field of view via recursive shadowcasting (8 octants), stored in a local grid. */
class FieldOfView {
public:
    using OpaqueFn = std::function<bool(int, int)>;
    using VisibleFn = std::function<void(int, int)>;

    explicit FieldOfView(int radius);

    void compute(int ox, int oy, OpaqueFn isOpaque, VisibleFn onVisible = {});
    bool isVisible(int x, int y) const;

    int radius() const { return radius_; }
    int originX() const { return ox_; }
    int originY() const { return oy_; }
    /** Bumped on every recompute. */
    uint32_t version() const { return version_; }

private:
    void mark(int x, int y);
    void cast(int row, double start, double end, int xx, int xy, int yx, int yy);

    int radius_, size_;
    std::vector<uint8_t> visible_;
    int ox_ = 0, oy_ = 0;
    uint32_t version_ = 0;
    OpaqueFn opaque_;
    VisibleFn onVisible_;
};

}  // namespace mm
