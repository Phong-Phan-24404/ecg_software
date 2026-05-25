#include "ai/heartbeat_classifier.h"

#include "ai/beat_preprocessor.h"

#include <QFileInfo>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <numeric>
#include <vector>

#ifdef ECG_ENABLE_VITIS_AI
#include <vart/runner_ext.hpp>
#include <xir/attrs/attrs.hpp>
#include <xir/graph/graph.hpp>
#include <xir/subgraph.hpp>
#include <xir/tensor/tensor.hpp>
#endif

namespace
{
QString classShortName(const int index)
{
    static const QStringList labels = {"N", "S", "V", "F", "Q"};
    return labels.value(index, "Q");
}

QString classLongName(const int index)
{
    static const QStringList labels = {
        "Normal",
        "Supraventricular",
        "Ventricular",
        "Fusion",
        "Unknown"};
    return labels.value(index, "Unknown");
}

AiBeatResult makeResultFromProbabilities(const QVector<float> &probabilities)
{
    AiBeatResult result;
    result.valid = !probabilities.isEmpty();
    result.probabilities = probabilities;

    if (!result.valid)
    {
        return result;
    }

    auto maxIt = std::max_element(probabilities.begin(), probabilities.end());
    const int classIndex = static_cast<int>(std::distance(probabilities.begin(), maxIt));

    result.classIndex = classIndex;
    result.label = classShortName(classIndex);
    result.displayLabel = QString("%1 (%2)").arg(classLongName(classIndex), result.label);
    result.confidence = *maxIt;
    result.abnormal = classIndex != 0;
    result.needsReview = result.abnormal || result.confidence < 0.70f;
    return result;
}

QVector<float> softmax(const QVector<float> &values)
{
    QVector<float> probabilities(values.size(), 0.0f);

    if (values.isEmpty())
    {
        return probabilities;
    }

    const float maxValue = *std::max_element(values.begin(), values.end());
    double sum = 0.0;

    for (int index = 0; index < values.size(); ++index)
    {
        probabilities[index] = std::exp(values[index] - maxValue);
        sum += probabilities[index];
    }

    if (sum <= 0.0)
    {
        return probabilities;
    }

    for (float &value : probabilities)
    {
        value = static_cast<float>(static_cast<double>(value) / sum);
    }

    return probabilities;
}

class HeuristicHeartbeatClassifier final : public IHeartbeatClassifier
{
public:
    bool load(const QString &modelPath, QString *errorMessage = nullptr) override
    {
        modelPath_ = modelPath;
        loaded_ = true;

        if (errorMessage != nullptr)
        {
            *errorMessage = QFileInfo(modelPath).exists()
                                ? "Vitis AI is disabled in this build. Using deterministic WSL simulation."
                                : "Model file not found. Using deterministic WSL simulation.";
        }

        return true;
    }

    bool isLoaded() const override
    {
        return loaded_;
    }

    QString runtimeName() const override
    {
        return "WSL simulation";
    }

    QString statusText() const override
    {
        return loaded_ ? "Loaded (simulation)" : "Not loaded";
    }

    AiBeatResult classifyBeat(const QVector<double> &beatWindow, int) override
    {
        const QVector<float> input = BeatPreprocessor::toModelInput187(beatWindow);

        if (input.isEmpty())
        {
            return {};
        }

        float maxValue = 0.0f;
        float minValue = 1.0f;
        int maxIndex = 0;
        double mean = 0.0;

        for (int index = 0; index < input.size(); ++index)
        {
            const float value = input[index];
            mean += value;
            if (value > maxValue)
            {
                maxValue = value;
                maxIndex = index;
            }
            minValue = std::min(minValue, value);
        }

        mean /= static_cast<double>(input.size());

        double energy = 0.0;
        for (const float value : input)
        {
            const double delta = static_cast<double>(value) - mean;
            energy += delta * delta;
        }
        energy = std::sqrt(energy / static_cast<double>(input.size()));

        // This fallback intentionally does NOT claim to be the real AI model. It lets
        // the MVC GUI and DevOps path be developed on WSL without DPU hardware.
        QVector<float> logits = {2.6f, 0.4f, 0.4f, 0.1f, 0.1f};

        if (energy > 0.25 || maxIndex < 55 || maxIndex > 135)
        {
            logits = {0.8f, 0.5f, 2.3f, 0.2f, 0.1f};
        }
        else if ((maxValue - minValue) < 0.35f)
        {
            logits = {0.4f, 0.2f, 0.2f, 0.1f, 1.8f};
        }

        AiBeatResult result = makeResultFromProbabilities(softmax(logits));
        result.runtime = runtimeName();
        return result;
    }

private:
    QString modelPath_;
    bool loaded_ = false;
};

#ifdef ECG_ENABLE_VITIS_AI
std::vector<const xir::Subgraph *> collectDpuSubgraphs(const xir::Subgraph *subgraph)
{
    std::vector<const xir::Subgraph *> result;

    if (subgraph == nullptr)
    {
        return result;
    }

    if (subgraph->has_attr("device") && subgraph->get_attr<std::string>("device") == "DPU")
    {
        result.push_back(subgraph);
        return result;
    }

    for (const auto &child : subgraph->children_topological_sort())
    {
        const auto childResult = collectDpuSubgraphs(child);
        result.insert(result.end(), childResult.begin(), childResult.end());
    }

    return result;
}

int tensorElementCount(const xir::Tensor *tensor)
{
    if (tensor == nullptr)
    {
        return 0;
    }

    int size = 1;
    for (const int dimension : tensor->get_shape())
    {
        size *= std::max(1, dimension);
    }
    return size;
}

int tensorFixPoint(const xir::Tensor *tensor)
{
    if (tensor != nullptr && tensor->has_attr("fix_point"))
    {
        return tensor->get_attr<int>("fix_point");
    }

    return 0;
}

class DpuXmodelHeartbeatClassifier final : public IHeartbeatClassifier
{
public:
    bool load(const QString &modelPath, QString *errorMessage = nullptr) override
    {
        try
        {
            graph_ = xir::Graph::deserialize(modelPath.toStdString());
            const auto subgraphs = collectDpuSubgraphs(graph_->get_root_subgraph());

            if (subgraphs.empty())
            {
                if (errorMessage != nullptr)
                {
                    *errorMessage = "The xmodel does not contain a DPU subgraph.";
                }
                return false;
            }

            auto attrs = xir::Attrs::create();
            runner_ = vart::RunnerExt::create_runner(subgraphs.front(), attrs.get());
            inputBuffers_ = runner_->get_inputs();
            outputBuffers_ = runner_->get_outputs();

            if (inputBuffers_.empty() || outputBuffers_.empty())
            {
                if (errorMessage != nullptr)
                {
                    *errorMessage = "Cannot allocate VART input/output tensor buffers.";
                }
                return false;
            }

            modelPath_ = modelPath;
            loaded_ = true;
            return true;
        }
        catch (const std::exception &error)
        {
            if (errorMessage != nullptr)
            {
                *errorMessage = QString("Cannot load xmodel: %1").arg(error.what());
            }
            return false;
        }
    }

    bool isLoaded() const override
    {
        return loaded_;
    }

    QString runtimeName() const override
    {
        return "Vitis AI DPU";
    }

    QString statusText() const override
    {
        return loaded_ ? "Loaded on DPU" : "Not loaded";
    }

    AiBeatResult classifyBeat(const QVector<double> &beatWindow, int) override
    {
        if (!loaded_ || inputBuffers_.empty() || outputBuffers_.empty())
        {
            return {};
        }

        const QVector<float> input = BeatPreprocessor::toModelInput187(beatWindow);
        auto *inputTensor = inputBuffers_[0]->get_tensor();
        auto *outputTensor = outputBuffers_[0]->get_tensor();
        const int inputElements = tensorElementCount(inputTensor);
        const int outputElements = tensorElementCount(outputTensor);

        if (inputElements <= 0 || outputElements <= 0)
        {
            return {};
        }

        auto inputData = inputBuffers_[0]->data({0, 0, 0, 0});
        auto outputData = outputBuffers_[0]->data({0, 0, 0, 0});
        auto *inputPtr = reinterpret_cast<int8_t *>(inputData.first);
        auto *outputPtr = reinterpret_cast<int8_t *>(outputData.first);

        if (inputPtr == nullptr || outputPtr == nullptr)
        {
            return {};
        }

        const int inputFix = tensorFixPoint(inputTensor);
        const float inputScale = std::pow(2.0f, static_cast<float>(inputFix));

        for (int index = 0; index < inputElements; ++index)
        {
            const float value = input[index % input.size()];
            const int quantized = static_cast<int>(std::round(value * inputScale));
            inputPtr[index] = static_cast<int8_t>(std::clamp(quantized, -128, 127));
        }

        const auto job = runner_->execute_async(inputBuffers_, outputBuffers_);
        runner_->wait(static_cast<int>(job.first), -1);

        const int outputFix = tensorFixPoint(outputTensor);
        const float outputScale = std::pow(2.0f, static_cast<float>(outputFix));
        QVector<float> values;
        values.reserve(std::min(outputElements, 5));

        for (int index = 0; index < outputElements && index < 5; ++index)
        {
            values.append(static_cast<float>(outputPtr[index]) / std::max(1.0f, outputScale));
        }

        if (values.size() == 5)
        {
            // The DPU subgraph normally ends before Softmax; apply Softmax in C++.
            AiBeatResult result = makeResultFromProbabilities(softmax(values));
            result.runtime = runtimeName();
            return result;
        }

        return {};
    }

private:
    QString modelPath_;
    bool loaded_ = false;
    std::unique_ptr<xir::Graph> graph_;
    std::unique_ptr<vart::RunnerExt> runner_;
    std::vector<vart::TensorBuffer *> inputBuffers_;
    std::vector<vart::TensorBuffer *> outputBuffers_;
};
#endif
}  // namespace

std::shared_ptr<IHeartbeatClassifier> createDefaultHeartbeatClassifier()
{
#ifdef ECG_ENABLE_VITIS_AI
    return std::make_shared<DpuXmodelHeartbeatClassifier>();
#else
    return std::make_shared<HeuristicHeartbeatClassifier>();
#endif
}
