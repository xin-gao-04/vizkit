#pragma once

#include <QElapsedTimer>
#include <QVector>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace vizkit { namespace benchmarks {

class Samples {
public:
    void add(double value) { values_.append(value); }

    void report(const char* name, const char* unit = "ms")
    {
        std::sort(values_.begin(), values_.end());
        const int count = values_.size();
        const auto median = (values_.at((count - 1) / 2) + values_.at(count / 2)) / 2;
        const int p95 = static_cast<int>(std::ceil(count * 0.95)) - 1;
        std::printf("BENCH name=%s median_%s=%.6f p95_%s=%.6f samples=%d\n",
                    name, unit, median, unit, values_.at(p95), count);
    }

private:
    QVector<double> values_;
};

template<class Operation>
void measure(const char* name, Operation operation, int count = 25)
{
    Samples samples;
    for (int i = -5; i < count; ++i) {
        QElapsedTimer clock;
        clock.start();
        operation(i + 5);
        if (i >= 0)
            samples.add(clock.nsecsElapsed() / 1e6);
    }
    samples.report(name);
}

}} // namespace vizkit::benchmarks
