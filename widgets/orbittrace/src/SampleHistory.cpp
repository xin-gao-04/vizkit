#include <vizkit/orbittrace/TrajectoryCanvas.h>

#include <algorithm>

namespace vizkit { namespace orbittrace {

void TrajectoryCanvas::Bounds::include(const Bounds& other)
{
    minimum = {std::min(minimum.x, other.minimum.x), std::min(minimum.y, other.minimum.y),
               std::min(minimum.z, other.minimum.z)};
    maximum = {std::max(maximum.x, other.maximum.x), std::max(maximum.y, other.maximum.y),
               std::max(maximum.z, other.maximum.z)};
}

const MotionSample& TrajectoryCanvas::SampleHistory::operator[](size_t i) const
{
    const size_t offset = firstOffset + i;
    return blocks[offset / sampleBlockSize].data[offset % sampleBlockSize];
}

double TrajectoryCanvas::SampleHistory::speedAt(size_t i) const
{
    const size_t offset = firstOffset + i;
    return blocks[offset / sampleBlockSize].speeds[offset % sampleBlockSize];
}

TrajectoryCanvas::SampleHistory::BlockView TrajectoryCanvas::SampleHistory::block(size_t index) const
{
    const size_t first = index == 0 ? 0 : index * sampleBlockSize - firstOffset;
    const size_t end = std::min(count, (index + 1) * sampleBlockSize - firstOffset);
    const auto& stored = blocks[index];
    return {first, end, stored.bounds, stored.maxSpeed, index == 0 && firstOffset != 0};
}

void TrajectoryCanvas::SampleHistory::append(const MotionSample& sample, const Bounds& bounds, double speed)
{
    const size_t slot = (firstOffset + count) % sampleBlockSize;
    if (slot == 0) {
        blocks.emplace_back();
        blocks.back().bounds = bounds;
    } else {
        blocks.back().bounds.include(bounds);
    }
    blocks.back().data[slot] = sample;
    blocks.back().speeds[slot] = speed;
    blocks.back().maxSpeed = std::max(blocks.back().maxSpeed, speed);
    ++count;
}

size_t TrajectoryCanvas::SampleHistory::discardBefore(double cutoff)
{
    const size_t previousCount = count;
    while (count && front().time < cutoff) {
        const size_t available = std::min(count, size_t(sampleBlockSize) - firstOffset);
        const auto& records = blocks.front().data;
        if (records[firstOffset + available - 1].time < cutoff) {
            count -= available;
            blocks.pop_front();
            firstOffset = 0;
            continue;
        }
        // The cutoff falls within this one block. Its last record is retained.
        do {
            ++firstOffset;
            --count;
        } while (records[firstOffset].time < cutoff);
        break;
    }
    return previousCount - count;
}

}} // namespace vizkit::orbittrace
