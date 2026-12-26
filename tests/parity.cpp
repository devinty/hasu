#include <QCoreApplication>
#include <QFile>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <hasu_kernel.h>
#include <cmath>
#include <cstdio>
#include <memory>

static QByteArray invoke(hasu_workspace *db, const char *operation, const QByteArray &input) {
    char *output = nullptr, *error = nullptr;
    auto status = hasu_call(db, operation, input.constData(), nullptr, nullptr, &output, &error);
    if (status)
        std::fprintf(stderr, "%s: %s\n", operation, error ? error : "");
    QByteArray result(output);
    hasu_free(output);
    hasu_free(error);
    return result;
}

static bool load(QJSEngine &engine, const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QString cleaned;
    for (auto line : QString::fromUtf8(file.readAll()).split(u'\n')) {
        if (!line.startsWith(u'.')) {
            if (line.startsWith(QStringLiteral("export ")))
                line.remove(0, 7);
            cleaned += line + u'\n';
        }
    }
    auto result = engine.evaluate(cleaned, path);
    if (result.isError())
        std::fprintf(stderr, "%s\n", qPrintable(result.toString()));
    return !result.isError();
}

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    if (argc != 2)
        return 1;
    auto root = QString::fromLocal8Bit(argv[1]) + QStringLiteral("/qml/logic/");
    QJSEngine oracle;
    if (!load(oracle, root + QStringLiteral("Practice.js")) || !load(oracle, root + QStringLiteral("ExamProfiles.mjs")))
        return 2;
    hasu_workspace *raw = nullptr;
    if (hasu_open(":memory:", &raw, nullptr))
        return 3;
    std::unique_ptr<hasu_workspace, decltype(&hasu_close)> db(raw, &hasu_close);
    auto jsArray = [&](const QString &expression) {
        return QJsonDocument::fromJson(oracle.evaluate(QStringLiteral("JSON.stringify(") + expression + u')').toString().toUtf8()).array();
    };
    for (const QByteArray mode : {"weighted", "equal", "range", "manual"}) {
        QByteArray groups = R"([{"weight":3000,"quota":2,"weightRange":[2000,4000]},
                                {"weight":3000,"quota":2,"weightRange":[2000,4000]},
                                {"weight":4000,"quota":3,"weightRange":[3000,5000]}])";
        auto request = "{\"mode\":\"" + mode + "\",\"groups\":" + groups + ",\"weights\":[3000,3000,4000],\"total\":7}";
        auto actual = QJsonDocument::fromJson(invoke(raw, "blueprint.allocate", request)).array();
        auto expected = jsArray(QString::fromUtf8("quotas(" + groups + ", '" + mode + "', 7)"));
        if (actual.size() != 3 || actual != expected)
            return 4;
    }
    for (const QByteArray weights : {"[1,1,1]", "[0,0,0]", "[0,1,0]", "[10000,1,1]", "[]"}) {
        for (const QByteArray total : {"0", "1", "2", "11", "10001"}) {
            auto actual = invoke(raw, "blueprint.allocate", "{\"weights\":" + weights + ",\"total\":" + total + "}");
            auto expected = jsArray(QString::fromUtf8("distribute(" + weights + "," + total + ")"));
            if (actual.isEmpty() || QJsonDocument::fromJson(actual).array() != expected)
                return 10;
        }
    }
    const QByteArray questions = R"([
        {"prompt":"Select labels","section":"A","choices":["A","B","C"],"correct":[0,2],"maxMarks":4},
        {"prompt":"Enter a value","section":"B","type":"numerical","choices":[],"correct":["3"],"tolerance":0.1},
        {"prompt":"Enter a label","section":"B","type":"fill","choices":[],"correct":["ÄBC"],"negativeMark":0.7},
        {"prompt":"Explain","section":"C","type":"descriptive","choices":[],"correct":[]},
        {"prompt":"No selection","section":"A","choices":["A","B"],"correct":[0]},
        {"prompt":"Checked blank","section":"A","choices":["A","B"],"correct":[0]}
    ])";
    if (invoke(raw, "question.import", questions).isEmpty())
        return 5;
    const QByteArray responses = R"([{"selection":[0,1]},{"selection":["3.05"]},{"selection":[" x "]},
                                    {"selection":["text"]},{"selection":[]},{"selection":[],"checked":true}])";
    for (const QByteArray marking : {
            R"({"correct":1.5,"wrong":0.25,"blank":0.1})",
            R"({"profileScoring":true,"correct":2,"wrong":0.5,"blank":0.2,"partial":true,"selectionPenalty":0.25,"domains":{"B":{"correct":3,"wrong":0.4,"blank":0}}})"}) {
        auto start = QJsonDocument::fromJson(invoke(raw, "exam.start", "{\"count\":6,\"marking\":" + marking + "}")).object();
        if (start.isEmpty())
            return 6;
        auto input = "{\"session\":" + QByteArray::number(start.value(QStringLiteral("session")).toInteger()) +
                     ",\"responses\":" + responses + "}";
        auto actual = QJsonDocument::fromJson(invoke(raw, "exam.complete", input)).object();
        auto expression = "JSON.stringify(summarize(" + questions +
            ", [[0,1],['3.05'],[' x '],['text'],[],[]], 0, '', " + marking + ", {}, [false,false,false,false,false,true]))";
        auto expected = QJsonDocument::fromJson(oracle.evaluate(QString::fromUtf8(expression)).toString().toUtf8()).object();
        if (actual.isEmpty() || expected.isEmpty())
            return 7;
        for (const auto *field : {"correct", "wrong", "blank", "pending", "total", "gradable", "points", "penalty", "maxPoints", "partialPoints"}) {
            auto name = QString::fromLatin1(field);
            if (!actual.contains(name) || std::abs(actual.value(name).toDouble() - expected.value(name).toDouble()) > 1e-10)
                return 8;
        }
        if (actual.value(QStringLiteral("sections")) != expected.value(QStringLiteral("sections")))
            return 9;
    }
    const QByteArray edgeQuestions = R"([
        {"prompt":"Exact zero","section":"Edge","type":"numerical","choices":[],"correct":["0"],"tolerance":0},
        {"prompt":"Outside zero tolerance","section":"Edge","type":"numerical","choices":[],"correct":["0"],"tolerance":0},
        {"prompt":"Unicode whitespace","section":"Edge","type":"fill","choices":[],"correct":["ÉTÉ"]},
        {"prompt":"Manual wrong","section":"Edge","type":"descriptive","choices":[],"correct":[],"negativeMark":0.75},
        {"prompt":"Manual right","section":"Edge","type":"descriptive","choices":[],"correct":[]},
        {"prompt":"Manual blank","section":"Edge","type":"descriptive","choices":[],"correct":[]},
        {"prompt":"Unordered exact","section":"Edge","choices":["A","B","C"],"correct":[0,2]}
    ])";
    if (invoke(raw, "question.import", edgeQuestions).isEmpty())
        return 11;
    auto edge = QJsonDocument::fromJson(invoke(raw, "exam.start", R"({"section":"Edge","count":7})")).object();
    if (edge.isEmpty())
        return 12;
    auto input = "{\"session\":" + QByteArray::number(edge.value(QStringLiteral("session")).toInteger()) +
        R"(,"responses":[{"selection":["-0"]},{"selection":["0.001"]},{"selection":["　été "]},
        {"selection":["text"],"grade":"wrong"},{"selection":["text"],"grade":"correct"},{"selection":[]},
        {"selection":[2,0]}]})";
    auto actual = QJsonDocument::fromJson(invoke(raw, "exam.complete", input)).object();
    auto expression = "summarize(" + edgeQuestions +
        ", [['-0'],['0.001'],['　été '],['text'],['text'],[],[2,0]], 0, '', null, {3:'wrong',4:'correct'})";
    auto expected = QJsonDocument::fromJson(oracle.evaluate(QString::fromUtf8("JSON.stringify(" + expression + ")"))
                                           .toString().toUtf8()).object();
    for (const auto *field : {"correct", "wrong", "blank", "pending", "total", "gradable", "points",
                              "penalty", "maxPoints", "partialPoints", "sections"}) {
        auto name = QString::fromLatin1(field);
        if (!expected.contains(name) || actual.value(name) != expected.value(name))
            return 13;
    }
    return 0;
}
