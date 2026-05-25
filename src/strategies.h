#pragma once

#include "ecg_types.h"

#include <QString>
#include <QVector>

#include <memory>

class FilterStrategy
{
public:
    virtual ~FilterStrategy() = default;
    virtual QString name() const = 0;
    virtual QVector<double> apply(const QVector<double> &history, const QVector<double> &keys) const = 0;
};

std::unique_ptr<FilterStrategy> makeFilterStrategy(FilterPreset preset);
