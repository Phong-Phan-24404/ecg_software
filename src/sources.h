#pragma once

#include <QByteArray>
#include <QSerialPort>
#include <QString>
#include <QVector>

class SignalSource
{
public:
    virtual ~SignalSource() = default;
    virtual bool open(QString *errorMessage) = 0;
    virtual QVector<double> readChunk() = 0;
    virtual bool atEnd() const = 0;
    virtual int chunkSize() const = 0;
};

class CsvSignalSource final : public SignalSource
{
public:
    explicit CsvSignalSource(QString filePath, int chunkSize = 8);

    bool open(QString *errorMessage) override;
    QVector<double> readChunk() override;
    bool atEnd() const override;
    int chunkSize() const override;

private:
    QString filePath_;
    QVector<double> data_;
    int chunkSize_ = 8;
    int cursor_ = 0;
};

class SerialSignalSource final : public SignalSource
{
public:
    explicit SerialSignalSource(QString portName, int baudRate = 115200);

    bool open(QString *errorMessage) override;
    QVector<double> readChunk() override;
    bool atEnd() const override;
    int chunkSize() const override;

private:
    QString portName_;
    int baudRate_ = 115200;
    QSerialPort port_;
    QByteArray buffer_;
};
