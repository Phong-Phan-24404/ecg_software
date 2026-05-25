#include "strategies.h"

#include <algorithm>
#include <array>
#include <utility>

namespace
{
QVector<double> tailOf(const QVector<double> &signal, int tailSize)
{
    if (tailSize <= 0 || signal.isEmpty())
    {
        return {};
    }

    const int start = std::max(0, signal.size() - tailSize);
    QVector<double> tail;
    tail.reserve(signal.size() - start);

    for (int index = start; index < signal.size(); ++index)
    {
        tail.append(signal[index]);
    }

    return tail;
}

QVector<double> applyAll(
    const QVector<double> &data,
    const std::array<double, 7> &b,
    const std::array<double, 7> &a)
{
    if (data.isEmpty())
    {
        return {};
    }

    QVector<double> filtered(data.size(), 0.0);

    for (int index = 0; index < data.size(); ++index)
    {
        const int feedForwardLimit = std::min(6, data.size() - 1 - index);

        for (int tap = 0; tap <= feedForwardLimit; ++tap)
        {
            filtered[index + tap] += data[index] * b[static_cast<std::size_t>(tap)];
        }

        const int feedbackLimit = std::min(5, data.size() - 2 - index);
        const double accumulator = -filtered[index];

        for (int tap = 0; tap <= feedbackLimit; ++tap)
        {
            filtered[index + tap + 1] += accumulator * a[static_cast<std::size_t>(tap + 1)];
        }
    }

    return filtered;
}

class ButterworthTailStrategy final : public FilterStrategy
{
public:
    ButterworthTailStrategy(QString label, std::array<double, 7> b, std::array<double, 7> a)
        : label_(std::move(label)), b_(b), a_(a)
    {
    }

    QString name() const override
    {
        return label_;
    }

    QVector<double> apply(const QVector<double> &history, const QVector<double> &keys) const override
    {
        return tailOf(applyAll(history, b_, a_), keys.size());
    }

private:
    QString label_;
    std::array<double, 7> b_;
    std::array<double, 7> a_;
};

class ForwardBackwardStrategy final : public FilterStrategy
{
public:
    ForwardBackwardStrategy(QString label, std::array<double, 7> b, std::array<double, 7> a)
        : label_(std::move(label)), b_(b), a_(a)
    {
    }

    QString name() const override
    {
        return label_;
    }

    QVector<double> apply(const QVector<double> &history, const QVector<double> &keys) const override
    {
        QVector<double> forward = applyAll(history, b_, a_);
        std::reverse(forward.begin(), forward.end());

        QVector<double> backward = applyAll(forward, b_, a_);
        std::reverse(backward.begin(), backward.end());

        return tailOf(backward, keys.size());
    }

private:
    QString label_;
    std::array<double, 7> b_;
    std::array<double, 7> a_;
};

class NoFilterStrategy final : public FilterStrategy
{
public:
    QString name() const override
    {
        return "None";
    }

    QVector<double> apply(const QVector<double> &, const QVector<double> &) const override
    {
        return {};
    }
};

std::array<double, 7> bandpass10_20B()
{
    return {0.00072570895160154868, -0.0, -0.0021771268548046456, -0.0,
            0.0021771268548046456, -0.0, -0.00072570895160154868};
}

std::array<double, 7> bandpass10_20A()
{
    return {1.0, -5.4143040199969077, 12.409518868546026, -15.404517279178839,
            10.922127801362153, -4.194632661109563, 0.682124952012655};
}

std::array<double, 7> bandpass1_35B()
{
    return {0.0195244532080388, -0.0, -0.058573359624116396, -0.0,
            0.058573359624116396, -0.0, -0.0195244532080388};
}

std::array<double, 7> bandpass1_35A()
{
    return {1.0, -4.6923136391650129, 9.21715350373313, -9.7580414797826034,
            5.9010267641834275, -1.9348516388277224, 0.26702766217982671};
}

std::array<double, 7> bandpass07_40B()
{
    return {0.02809822517670249, -0.0, -0.084294675530107471, -0.0,
            0.084294675530107471, -0.0, -0.02809822517670249};
}

std::array<double, 7> bandpass07_40A()
{
    return {1.0, -4.50570708124942, 8.4841478261756222, -8.6265471258874982,
            5.0382845408450931, -1.6048993348301228, 0.21472173464013};
}

std::array<double, 7> bandpass5_25B()
{
    return {0.0048805607452786148, -0.0, -0.014641682235835845, -0.0,
            0.014641682235835845, -0.0, -0.0048805607452786148};
}

std::array<double, 7> bandpass5_25A()
{
    return {1.0, -5.1228009966562542, 11.057048672035068, -12.88379186657323,
            8.5535604662290989, -3.0686424109144586, 0.46469118833975};
}
}  // namespace

std::unique_ptr<FilterStrategy> makeFilterStrategy(const FilterPreset preset)
{
    switch (preset)
    {
    case FilterPreset::Bandpass1_35:
        return std::make_unique<ButterworthTailStrategy>(
            "Bandpass 1-35 Butterworth",
            bandpass1_35B(),
            bandpass1_35A());

    case FilterPreset::Bandpass0_7_40:
        return std::make_unique<ButterworthTailStrategy>(
            "Bandpass 0.7-40 Butterworth",
            bandpass07_40B(),
            bandpass07_40A());

    case FilterPreset::Bandpass5_25:
        return std::make_unique<ButterworthTailStrategy>(
            "Bandpass 5-25 Butterworth",
            bandpass5_25B(),
            bandpass5_25A());

    case FilterPreset::Bandpass10_20:
        return std::make_unique<ButterworthTailStrategy>(
            "Bandpass 10-20 Butterworth",
            bandpass10_20B(),
            bandpass10_20A());

    case FilterPreset::Bandpass10_20Ff:
        return std::make_unique<ForwardBackwardStrategy>(
            "Bandpass 10-20 Forward/Backward",
            bandpass10_20B(),
            bandpass10_20A());

    case FilterPreset::None:
    default:
        return std::make_unique<NoFilterStrategy>();
    }
}
