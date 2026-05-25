#pragma once

#include "ecg_types.h"

#include <QDialog>
#include <QLabel>
#include <memory>

class QTextEdit;
class QPushButton;

class AiSummaryDialog final : public QDialog
{
    Q_OBJECT

public:
    explicit AiSummaryDialog(const AiSessionStats &stats, QWidget *parent = nullptr);
    ~AiSummaryDialog() override;

private:
    void setupUI();
    QString generateSummaryReport() const;
    QString generateSimpleSummary() const;
    QString generateClassificationTable() const;
    QString generateConfidenceSummary() const;
    QString generateInterpretation() const;

    AiSessionStats stats_;
    QTextEdit *reportText_ = nullptr;
    QPushButton *closeButton_ = nullptr;
    QPushButton *copyButton_ = nullptr;
};
