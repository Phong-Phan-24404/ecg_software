#include "sources.h"

#include <QFile>
#include <QTextStream>

#include <utility>

CsvSignalSource::CsvSignalSource(QString filePath, const int chunkSize)
    : filePath_(std::move(filePath)), chunkSize_(chunkSize)
{
}

bool CsvSignalSource::open(QString *errorMessage)
{
    QFile file(filePath_);

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        if (errorMessage != nullptr)
        {
            *errorMessage = QString("Cannot open CSV: %1").arg(filePath_);
        }

        return false;
    }

    data_.clear();
    cursor_ = 0;
    QTextStream stream(&file);

    while (!stream.atEnd())
    {
        const QString line = stream.readLine().trimmed();

        if (line.isEmpty())
        {
            continue;
        }

        const QString firstColumn = line.split(',').value(0).trimmed();
        bool ok = false;
        const double value = firstColumn.toDouble(&ok);

        if (ok)
        {
            data_.append(value);
        }
    }

    if (data_.isEmpty())
    {
        if (errorMessage != nullptr)
        {
            *errorMessage = "CSV does not contain numeric samples in the first column.";
        }

        return false;
    }

    return true;
}

QVector<double> CsvSignalSource::readChunk()
{
    if (cursor_ >= data_.size())
    {
        return {};
    }

    const int count = std::min(chunkSize_, data_.size() - cursor_);
    QVector<double> chunk;
    chunk.reserve(count);

    for (int index = 0; index < count; ++index)
    {
        chunk.append(data_[cursor_ + index]);
    }

    cursor_ += count;
    return chunk;
}

bool CsvSignalSource::atEnd() const
{
    return cursor_ >= data_.size();
}

int CsvSignalSource::chunkSize() const
{
    return chunkSize_;
}

SerialSignalSource::SerialSignalSource(QString portName, const int baudRate)
    : portName_(std::move(portName)), baudRate_(baudRate)
{
}

bool SerialSignalSource::open(QString *errorMessage)
{
    port_.setPortName(portName_);
    port_.setBaudRate(baudRate_);
    port_.setParity(QSerialPort::NoParity);
    port_.setDataBits(QSerialPort::Data8);
    port_.setStopBits(QSerialPort::OneStop);
    port_.setFlowControl(QSerialPort::NoFlowControl);

    if (!port_.open(QIODevice::ReadOnly))
    {
        if (errorMessage != nullptr)
        {
            *errorMessage = QString("Cannot open serial port %1: %2")
                                .arg(portName_, port_.errorString());
        }

        return false;
    }

    return true;
}

QVector<double> SerialSignalSource::readChunk()
{
    if (!port_.isOpen())
    {
        return {};
    }

    buffer_.append(port_.readAll());

    QVector<double> samples;
    int cursor = 0;

    while (cursor < buffer_.size())
    {
        const quint8 first = static_cast<quint8>(buffer_.at(cursor));

        if (first < 128)
        {
            ++cursor;
            continue;
        }

        if (cursor + 1 >= buffer_.size())
        {
            break;
        }

        const quint8 second = static_cast<quint8>(buffer_.at(cursor + 1));
        samples.append((128.0 * (first - 128)) + second);
        cursor += 2;
    }

    if (cursor > 0)
    {
        buffer_.remove(0, cursor);
    }

    return samples;
}

bool SerialSignalSource::atEnd() const
{
    return false;
}

int SerialSignalSource::chunkSize() const
{
    return 0;
}
