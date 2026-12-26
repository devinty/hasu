#include "presentation.hpp"

#include <QJsonArray>
#include <QJsonValue>

namespace hasu {
namespace {

QString textOf(const QJsonValue &value) {
    if (value.isString())
        return value.toString();
    if (value.isDouble()) {
        const auto number = value.toDouble();
        if (number == static_cast<qint64>(number))
            return QString::number(static_cast<qint64>(number));
        return QString::number(number, 'g', 15);
    }
    if (value.isBool())
        return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    if (value.isObject()) {
        const auto object = value.toObject();
        for (const auto *key : {"text", "label", "value", "title", "content", "html"}) {
            const auto candidate = object.value(QLatin1String(key));
            if (candidate.isString() && !candidate.toString().trimmed().isEmpty())
                return candidate.toString();
        }
    }
    return {};
}

QString firstText(const QJsonObject &record, std::initializer_list<const char *> keys) {
    for (const auto *key : keys) {
        const auto value = record.value(QLatin1String(key));
        const auto text = textOf(value).trimmed();
        if (!text.isEmpty())
            return text;
    }
    return {};
}

QStringList listOf(const QJsonValue &value) {
    QStringList result;
    if (!value.isArray())
        return result;
    for (const auto &entry : value.toArray()) {
        const auto text = textOf(entry).trimmed();
        if (!text.isEmpty())
            result.append(text);
    }
    return result;
}

} // namespace

Presentation present(const QJsonObject &record) {
    Presentation view;
    view.title = firstText(record, {"prompt", "question", "questionText", "stem", "statement", "text", "title"});
    if (view.title.isEmpty())
        view.title = QStringLiteral("Untitled question");
    view.body = firstText(record, {"scenario", "passage", "context", "stimulus", "caseStudy", "description"});
    view.type = firstText(record, {"type", "questionType"});
    view.exam = firstText(record, {"exam", "examName", "testName"});
    view.section = firstText(record, {"section", "domain", "category", "subject"});
    view.topic = firstText(record, {"topic", "module"});

    for (const auto *key : {"choices", "options", "alternatives", "answers", "answerChoices", "answerOptions", "responses"}) {
        const auto candidate = record.value(QLatin1String(key));
        if (candidate.isArray()) {
            view.choices = listOf(candidate);
            view.hasChoices = !view.choices.isEmpty();
            if (view.hasChoices)
                break;
        } else if (candidate.isObject()) {
            const auto object = candidate.toObject();
            for (auto it = object.begin(); it != object.end(); ++it) {
                const auto text = textOf(it.value()).trimmed();
                if (!text.isEmpty())
                    view.choices.append(text);
            }
            view.hasChoices = !view.choices.isEmpty();
            if (view.hasChoices)
                break;
        }
    }

    QStringList searchParts{view.title, view.body, view.type, view.exam, view.section, view.topic};
    searchParts.append(view.choices);
    view.search = searchParts.join(QLatin1Char(' ')).toCaseFolded();
    return view;
}

} // namespace hasu
