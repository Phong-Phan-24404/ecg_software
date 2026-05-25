#include "ai_summary_dialog.h"

#include <QVBoxLayout>
#include <QTextEdit>
#include <QPushButton>
#include <QApplication>
#include <QClipboard>
#include <QMessageBox>
#include <cmath>

AiSummaryDialog::AiSummaryDialog(const AiSessionStats &stats, QWidget *parent)
    : QDialog(parent), stats_(stats)
{
    setupUI();
}

AiSummaryDialog::~AiSummaryDialog() = default;

void AiSummaryDialog::setupUI()
{
    setWindowTitle("AI Analysis Summary");
    setGeometry(100, 100, 900, 700);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(12);

    // Title
    auto *titleLabel = new QLabel(this);
    titleLabel->setText("<b style='font-size: 14px;'>AI ECG Classification Analysis Report</b>");
    layout->addWidget(titleLabel);

    // Report text area
    reportText_ = new QTextEdit(this);
    reportText_->setReadOnly(true);
    reportText_->setHtml(generateSummaryReport());
    reportText_->setMinimumHeight(500);
    layout->addWidget(reportText_);

    // Buttons
    auto *buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(8);

    copyButton_ = new QPushButton("Copy Summary", this);
    connect(copyButton_, &QPushButton::clicked, this, [this]()
    {
        QApplication::clipboard()->setText(reportText_->toPlainText());
        QMessageBox::information(this, "Info", "Summary copied to clipboard.");
    });
    buttonLayout->addWidget(copyButton_);

    buttonLayout->addStretch();

    closeButton_ = new QPushButton("Close", this);
    connect(closeButton_, &QPushButton::clicked, this, &QDialog::accept);
    buttonLayout->addWidget(closeButton_);

    layout->addLayout(buttonLayout);
}

QString AiSummaryDialog::generateSummaryReport() const
{
    if (stats_.totalBeats == 0)
    {
        return "<p style='color: #d1242f; font-size: 12px;'>"
               "<b>No valid AI classification result was available for this session.</b><br/>"
               "No heartbeats were successfully classified during the file reading process. "
               "This may indicate that the file did not contain valid ECG data or the AI model "
               "was not properly configured."
               "</p>";
    }

    QString html;
    html += "<div style='font-family: Arial, sans-serif; font-size: 11px; line-height: 1.6;'>";

    // Section A: Simple Summary
    html += generateSimpleSummary();

    // Section B: Classification Results Table
    html += generateClassificationTable();

    // Section C: Confidence Summary
    html += generateConfidenceSummary();

    // Section D: Interpretation for Review
    html += generateInterpretation();

    // // Section E: Safety Disclaimer
    // html += "<div style='background: #fff8c5; border: 2px solid #9a6700; padding: 10px; margin-top: 12px; "
    //         "border-radius: 4px;'>";
    // html += "<p style='margin: 0; font-weight: bold; color: #9a6700;'>⚠ Safety Disclaimer</p>";
    // html += "<p style='margin: 6px 0 0 0; color: #333;'>";
    // html += "This AI result is for research and decision-support only. "
    //         "It is <b>not a final medical diagnosis</b>. "
    //         "A qualified doctor or specialist should review the ECG signal before making any clinical conclusion."
    //         "</p>";
    // html += "</div>";

    html += "</div>";
    return html;
}

QString AiSummaryDialog::generateSimpleSummary() const
{
    QString summary;
    summary += "<div style='background: #dafbe1; border: 1px solid #1a7f37; padding: 10px; "
              "margin-bottom: 12px; border-radius: 4px;'>";
    summary += "<p style='margin: 0; font-size: 12px;'>";

    summary += QString("The AI analyzed <b>%1 heartbeat%2</b>. ")
        .arg(stats_.totalBeats)
        .arg(stats_.totalBeats != 1 ? "s" : "");

    const double abnormalPct = stats_.getAbnormalPercentage();

    if (abnormalPct < 5.0)
    {
        summary += "Most beats were classified as <b>normal</b>. ";
        summary += "No significant abnormalities were detected.";
    }
    else if (abnormalPct < 20.0)
    {
        summary += "Most beats were classified as <b>normal</b>. ";
        summary += QString("However, <b>%1%% of beats</b> were marked as abnormal or uncertain. ")
            .arg(QString::number(abnormalPct, 'f', 1));
        summary += "These should be reviewed by a qualified medical professional.";
    }
    else
    {
        summary += QString("<b>%1%% of beats</b> were classified as abnormal or uncertain. ")
            .arg(QString::number(abnormalPct, 'f', 1));
        summary += "These require careful review by a qualified medical professional.";
    }

    summary += "</p></div>";
    return summary;
}

QString AiSummaryDialog::generateClassificationTable() const
{
    QString table;
    table += "<div style='margin-bottom: 12px;'>";
    table += "<p style='margin: 0 0 8px 0; font-weight: bold; font-size: 12px;'>AI Classification Result</p>";
    table += "<table style='width: 100%; border-collapse: collapse; font-size: 11px;'>";
    table += "<tr style='background: #f0f0f0;'>";
    table += "<th style='border: 1px solid #ccc; padding: 6px; text-align: left;'>Class</th>";
    table += "<th style='border: 1px solid #ccc; padding: 6px; text-align: left;'>Description</th>";
    table += "<th style='border: 1px solid #ccc; padding: 6px; text-align: right;'>Count</th>";
    table += "<th style='border: 1px solid #ccc; padding: 6px; text-align: right;'>Percentage</th>";
    table += "</tr>";

    const QStringList classLabels = {"N", "S", "V", "F", "Q"};
    const QStringList descriptions = {
        "Normal beat",
        "Supraventricular ectopic beat",
        "Ventricular ectopic beat",
        "Fusion beat",
        "Unknown or unclassified beat"
    };

    for (int i = 0; i < 5; ++i)
    {
        const int count = stats_.classCounts[i];
        const double percentage = stats_.getClassPercentage(i);

        QString bgColor = (i == 2) ? "#ffe0e0" : "#ffffff";  // Highlight ventricular red
        QString textColor = (i == 2) ? "#d1242f" : "#000000";

        table += QString("<tr style='background: %1;'>");
        table += QString("<td style='border: 1px solid #ccc; padding: 6px; font-weight: bold; color: %2;'>%3</td>")
            .arg(bgColor, textColor, classLabels[i]);
        table += QString("<td style='border: 1px solid #ccc; padding: 6px;'>%1</td>")
            .arg(descriptions[i]);
        table += QString("<td style='border: 1px solid #ccc; padding: 6px; text-align: right;'>%1</td>")
            .arg(count);
        table += QString("<td style='border: 1px solid #ccc; padding: 6px; text-align: right;'>%1%%</td>")
            .arg(QString::number(percentage, 'f', 1));
        table += "</tr>";
    }

    table += "<tr style='background: #f9f9f9; font-weight: bold;'>";
    table += QString("<td style='border: 1px solid #ccc; padding: 6px;'>TOTAL</td>");
    table += "<td style='border: 1px solid #ccc; padding: 6px;'>All beats analyzed</td>";
    table += QString("<td style='border: 1px solid #ccc; padding: 6px; text-align: right;'>%1</td>")
        .arg(stats_.totalBeats);
    table += "<td style='border: 1px solid #ccc; padding: 6px; text-align: right;'>100.0%</td>";
    table += "</tr>";
    table += "</table></div>";

    return table;
}

QString AiSummaryDialog::generateConfidenceSummary() const
{
    QString confidence;
    confidence += "<div style='background: #e0f2fe; border: 1px solid #0284c7; padding: 10px; "
                  "margin-bottom: 12px; border-radius: 4px;'>";
    confidence += "<p style='margin: 0 0 8px 0; font-weight: bold; font-size: 12px;'>Confidence Summary</p>";

    const double avgConf = stats_.getAverageConfidence();
    const int lowConfCount = stats_.lowConfidenceCount;

    confidence += QString("<p style='margin: 4px 0;'><b>Average Confidence:</b> %1%%</p>")
        .arg(QString::number(avgConf * 100.0, 'f', 1));
    confidence += QString("<p style='margin: 4px 0;'><b>Highest Confidence:</b> %1%%</p>")
        .arg(QString::number(stats_.maxConfidence * 100.0, 'f', 1));
    confidence += QString("<p style='margin: 4px 0;'><b>Lowest Confidence:</b> %1%%</p>")
        .arg(QString::number(stats_.minConfidence * 100.0, 'f', 1));
    confidence += QString("<p style='margin: 4px 0;'><b>Low Confidence Predictions:</b> %1 beat%2</p>")
        .arg(lowConfCount)
        .arg(lowConfCount != 1 ? "s" : "");

    confidence += "<p style='margin: 6px 0 0 0; font-size: 10px; color: #555;'>";
    confidence += "Low confidence indicates the AI result is uncertain and should be reviewed carefully. ";
    confidence += "</p>";

    confidence += "</div>";
    return confidence;
}

QString AiSummaryDialog::generateInterpretation() const
{
    QString interp;
    interp += "<div style='background: #f3e5f5; border: 1px solid #7c3aed; padding: 10px; "
              "margin-bottom: 12px; border-radius: 4px;'>";
    interp += "<p style='margin: 0 0 8px 0; font-weight: bold; font-size: 12px;'>Interpretation for Review</p>";

    const double abnormalPct = stats_.getAbnormalPercentage();
    const double avgConf = stats_.getAverageConfidence();

    // Rule-based interpretation
    if (stats_.totalBeats == 0)
    {
        interp += "<p style='margin: 0; color: #d1242f;'>No beats were classified. "
                  "Check if the file contains valid ECG data.</p>";
    }
    else if (abnormalPct < 2.0 && avgConf > 0.85)
    {
        interp += "<p style='margin: 0;'><b>✓ Low Abnormality:</b> "
                  "The analyzed segment appears mostly normal according to the AI model, "
                  "with high confidence predictions.</p>";
    }
    else if (abnormalPct > 50.0)
    {
        interp += "<p style='margin: 0;'><b>⚠ High Abnormality:</b> "
                  "The AI detected a significant number of abnormal or uncertain beats. "
                  "This requires immediate review by a qualified medical professional.</p>";
    }
    else if (abnormalPct > 20.0)
    {
        interp += "<p style='margin: 0;'><b>⚠ Moderate Abnormality Detected:</b> "
                  "The AI detected abnormal beats in this segment. ";
        interp += "These should be reviewed carefully by a qualified medical professional.</p>";
    }
    else
    {
        interp += "<p style='margin: 0;'><b>ℹ Minor Abnormalities Noted:</b> "
                  "The segment is mostly normal, but some abnormal beats were detected. "
                  "Consider reviewing the identified abnormal beats.</p>";
    }

    // Confidence note
    if (avgConf < 0.70)
    {
        interp += "<p style='margin: 6px 0 0 0; color: #9a6700;'>";
        interp += "⚠ <b>Note:</b> Average confidence is below 70%. "
                  "Signal quality or model uncertainty may affect reliability. Manual review is recommended.";
        interp += "</p>";
    }

    // Ventricular beats note
    if (stats_.classCounts[2] > 0)  // V class
    {
        interp += "<p style='margin: 6px 0 0 0; color: #d1242f;'>";
        interp += "<b>Critical Note:</b> Ventricular ectopic beats (V) were detected. ";
        interp += "These require careful review by a qualified cardiologist or specialist.";
        interp += "</p>";
    }

    // Unknown beats note
    if (stats_.classCounts[4] > 0)  // Q class
    {
        interp += "<p style='margin: 6px 0 0 0; color: #9a6700;'>";
        interp += "<b>Note:</b> Some beats were classified as unknown or unclassified (Q). "
                  "These may require manual inspection.";
        interp += "</p>";
    }

    interp += "</div>";
    return interp;
}
