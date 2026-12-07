#pragma once

#include <QVector>
#include <utility>

namespace vizkit { namespace fluent {

template<class T>
class FluentRingBuffer
{
public:
    struct Segment { const T* data = nullptr; int size = 0; };

    explicit FluentRingBuffer(int capacity = 0) : storage_(qMax(0, capacity)) {}
    int size() const { return size_; }
    int capacity() const { return storage_.size(); }
    bool isEmpty() const { return size_ == 0; }

    const T& at(int index) const
    {
        Q_ASSERT(index >= 0 && index < size_);
        return storage_.at(offset(index));
    }

    // The two segments concatenate in oldest-to-newest order. A write invalidates them.
    Segment firstSegment() const
    {
        return isEmpty() ? Segment{} : Segment{storage_.constData() + head_, qMin(size_, capacity() - head_)};
    }
    Segment secondSegment() const
    {
        const int count = size_ - firstSegment().size;
        return count == 0 ? Segment{} : Segment{storage_.constData(), count};
    }

    void push(T value)
    {
        if (capacity() == 0)
            return;
        storage_[offset(size_)] = std::move(value);
        if (size_ == capacity())
            head_ = offset(1);
        else
            ++size_;
    }

    void clear()
    {
        discardOldest(size_);
    }

    void discardOldest(int count)
    {
        count = qBound(0, count, size_);
        for (int i = 0; i < count; ++i)
            storage_[offset(i)] = T{};
        size_ -= count;
        head_ = size_ == 0 ? 0 : offset(count);
    }

    // Retain the newest samples when shrinking.
    void setCapacity(int capacity)
    {
        capacity = qMax(0, capacity);
        if (capacity == this->capacity())
            return;
        FluentRingBuffer resized(capacity);
        for (int i = qMax(0, size_ - capacity); i < size_; ++i)
            resized.push(at(i));
        *this = std::move(resized);
    }

private:
    int offset(int index) const
    {
        const int toEnd = capacity() - head_;
        return index < toEnd ? head_ + index : index - toEnd;
    }

    QVector<T> storage_;
    int head_ = 0;
    int size_ = 0;
};

}} // namespace vizkit::fluent
