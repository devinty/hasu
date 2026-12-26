#include "analytics.hpp"
#include "exam.hpp"
#include "history.hpp"
#include "kernel_worker.hpp"
#include "presentation.hpp"
#include "question_bank.hpp"
#include "study_sets.hpp"
#include "transfer.hpp"
#include "workspace.hpp"

#include <QJsonArray>
#include <QJsonObject>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTest>

class DesktopUnits : public QObject {
    Q_OBJECT
private slots:
    void presentationUsesOriginalFields();
    void bankFacetsAndFilterArePresentationOnly();
    void studySetsPreviewAndPersist();
    void controllersRefuseWithoutWorkspace();
};

void DesktopUnits::presentationUsesOriginalFields() {
    const QJsonObject record{
        {QStringLiteral("question"), QStringLiteral("What is 2 + 2?")},
        {QStringLiteral("scenario"), QStringLiteral("Arithmetic warm-up")},
        {QStringLiteral("questionType"), QStringLiteral("numerical")},
        {QStringLiteral("domain"), QStringLiteral("Math")},
        {QStringLiteral("module"), QStringLiteral("Addition")},
        {QStringLiteral("examName"), QStringLiteral("Entrance")},
        {QStringLiteral("answerChoices"),
         QJsonArray{QStringLiteral("Three"), QStringLiteral("Four")}},
        {QStringLiteral("correct"), QJsonArray{1}}};
    const auto view = hasu::present(record);
    QCOMPARE(view.title, QStringLiteral("What is 2 + 2?"));
    QCOMPARE(view.body, QStringLiteral("Arithmetic warm-up"));
    QCOMPARE(view.type, QStringLiteral("numerical"));
    QCOMPARE(view.section, QStringLiteral("Math"));
    QCOMPARE(view.topic, QStringLiteral("Addition"));
    QCOMPARE(view.exam, QStringLiteral("Entrance"));
    QCOMPARE(view.choices, QStringList({QStringLiteral("Three"), QStringLiteral("Four")}));
    QVERIFY(view.hasChoices);
    QVERIFY(view.search.contains(QStringLiteral("arithmetic")));

    const auto objectChoices = hasu::present(QJsonObject{
        {QStringLiteral("prompt"), QStringLiteral("Pick")},
        {QStringLiteral("choices"),
         QJsonObject{{QStringLiteral("a"), QStringLiteral("First")},
                     {QStringLiteral("b"), QJsonObject{{QStringLiteral("text"), QStringLiteral("Second")}}}}}});
    QCOMPARE(objectChoices.choices,
             QStringList({QStringLiteral("First"), QStringLiteral("Second")}));
}

void DesktopUnits::bankFacetsAndFilterArePresentationOnly() {
    KernelWorker worker;
    Workspace workspace(&worker);
    QuestionBank bank(&worker, &workspace);
    BankFilter filter;
    filter.setSourceModel(&bank);

    const QJsonArray rows{
        QJsonObject{{QStringLiteral("row"), 4},
                    {QStringLiteral("question"),
                     QJsonObject{{QStringLiteral("prompt"), QStringLiteral("Alpha")},
                                 {QStringLiteral("section"), QStringLiteral("Math")},
                                 {QStringLiteral("topic"), QStringLiteral("Algebra")},
                                 {QStringLiteral("type"), QStringLiteral("choice")},
                                 {QStringLiteral("uid"), QStringLiteral("keep-me")},
                                 {QStringLiteral("choices"),
                                  QJsonArray{QStringLiteral("One"), QStringLiteral("Two")}}}}},
        QJsonObject{{QStringLiteral("row"), 9},
                    {QStringLiteral("question"),
                     QJsonObject{{QStringLiteral("prompt"), QStringLiteral("Beta")},
                                 {QStringLiteral("section"), QStringLiteral("Science")}}}}};
    bank.setRows(rows);

    QCOMPARE(bank.count(), 2);
    QCOMPARE(bank.sections(), QStringList({QStringLiteral("Math"), QStringLiteral("Science")}));
    QCOMPARE(bank.topics(), QStringList({QStringLiteral("Algebra")}));
    QCOMPARE(bank.sectionCounts().value(QStringLiteral("Math")).toInt(), 1);
    QCOMPARE(bank.presentedForRow(4).value(QStringLiteral("title")).toString(),
             QStringLiteral("Alpha"));
    QCOMPARE(bank.recordForRow(4).value(QStringLiteral("uid")).toString(),
             QStringLiteral("keep-me"));

    filter.setSearch(QStringLiteral("alp"));
    QCOMPARE(filter.rowCount(), 1);
    QCOMPARE(filter.at(0).value(QStringLiteral("title")).toString(), QStringLiteral("Alpha"));

    filter.setSearch({});
    filter.setSection(QStringLiteral("Science"));
    QCOMPARE(filter.rowCount(), 1);
    QCOMPARE(filter.at(0).value(QStringLiteral("title")).toString(), QStringLiteral("Beta"));

    filter.clearFilters();
    QCOMPARE(filter.rowCount(), 2);
    filter.setFacets(QStringLiteral("Math"), QStringLiteral("Algebra"), {},
                     QStringLiteral("choice"));
    QCOMPARE(filter.rowCount(), 1);
    QCOMPARE(filter.at(0).value(QStringLiteral("rowId")).toString(), QStringLiteral("4"));
    filter.setFacets({}, {}, {}, QStringLiteral("descriptive"));
    QCOMPARE(filter.rowCount(), 0);
    filter.clearFilters();
    QCOMPARE(filter.rowCount(), 2);
    QVERIFY(!bank.presentedForRow(4).value(QStringLiteral("record")).toMap().isEmpty());
}

void DesktopUnits::studySetsPreviewAndPersist() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    KernelWorker worker;
    Workspace workspace(&worker);
    QVERIFY(workspace.openWorkspace(QUrl::fromLocalFile(directory.path())));
    QTRY_VERIFY_WITH_TIMEOUT(workspace.isOpen(), 5000);

    StudySets sets(&worker, &workspace);
    QSignalSpy reloadSpy(&sets, &StudySets::reloadFinished);
    const auto reloadJob = sets.reload();
    QVERIFY(reloadJob != 0);
    QTRY_COMPARE_WITH_TIMEOUT(reloadSpy.count(), 1, 5000);
    QVERIFY(reloadSpy.takeFirst().at(1).toBool());

    const QVariantList groups{QVariantMap{{QStringLiteral("section"), QStringLiteral("A")}},
                              QVariantMap{{QStringLiteral("section"), QStringLiteral("B")}},
                              QVariantMap{{QStringLiteral("section"), QStringLiteral("C")}}};
    QSignalSpy allocationSpy(&sets, &StudySets::allocationFinished);
    const auto canceledJob = sets.previewAllocation(10, QStringLiteral("equal"), groups);
    QVERIFY(canceledJob != 0);
    sets.cancelAllocation();
    QCOMPARE(allocationSpy.count(), 1);
    const auto canceled = allocationSpy.takeFirst();
    QCOMPARE(canceled.at(0).toULongLong(), canceledJob);
    QVERIFY(!canceled.at(1).toBool());

    const auto previewJob = sets.previewAllocation(10, QStringLiteral("equal"), groups);
    QVERIFY(previewJob != 0);
    QTRY_COMPARE_WITH_TIMEOUT(allocationSpy.count(), 1, 5000);
    const auto preview = allocationSpy.takeFirst();
    QCOMPARE(preview.at(0).toULongLong(), previewJob);
    QVERIFY(preview.at(1).toBool());
    int sum = 0;
    for (const auto &count : preview.at(2).toList())
        sum += count.toInt();
    QCOMPARE(sum, 10);

    QSignalSpy saveSpy(&sets, &StudySets::saveFinished);
    const auto saveJob = sets.save(QVariantMap{
        {QStringLiteral("name"), QStringLiteral("Unit set")},
        {QStringLiteral("count"), 5},
        {QStringLiteral("types"), QVariantList{QStringLiteral("choice")}},
        {QStringLiteral("mode"), QStringLiteral("equal")},
        {QStringLiteral("groups"), groups}});
    QVERIFY(saveJob != 0);
    QTRY_COMPARE_WITH_TIMEOUT(saveSpy.count(), 1, 5000);
    const auto savedResult = saveSpy.takeFirst();
    QCOMPARE(savedResult.at(0).toULongLong(), saveJob);
    const auto saved = savedResult.at(1).toMap();
    QVERIFY2(saved.value(QStringLiteral("ok")).toBool(),
             qPrintable(saved.value(QStringLiteral("error")).toString()));
    QTRY_VERIFY_WITH_TIMEOUT(sets.loaded() && !sets.busy() && sets.count() == 1, 5000);
    QCOMPARE(sets.at(0).value(QStringLiteral("name")).toString(), QStringLiteral("Unit set"));
    QCOMPARE(sets.indexOfId(saved.value(QStringLiteral("id")).toString()), 0);

    const auto invalidJob = sets.save(QVariantMap{
        {QStringLiteral("name"), QStringLiteral("Too many")},
        {QStringLiteral("count"), 2},
        {QStringLiteral("mode"), QStringLiteral("manual")},
        {QStringLiteral("groups"), groups}});
    QVERIFY(invalidJob != 0);
    QTRY_COMPARE_WITH_TIMEOUT(saveSpy.count(), 1, 5000);
    const auto invalid = saveSpy.takeFirst().at(1).toMap();
    QVERIFY(!invalid.value(QStringLiteral("ok")).toBool());
    QVERIFY(!invalid.value(QStringLiteral("error")).toString().isEmpty());

    QTemporaryFile profile;
    QVERIFY(profile.open());
    const auto profileBytes = QJsonDocument(QJsonObject{
        {QStringLiteral("id"), QStringLiteral("imported-unit")},
        {QStringLiteral("name"), QStringLiteral("Imported unit set")},
        {QStringLiteral("count"), 5},
        {QStringLiteral("mode"), QStringLiteral("equal")},
        {QStringLiteral("groups"), QJsonArray::fromVariantList(groups)}})
                                .toJson(QJsonDocument::Compact);
    QCOMPARE(profile.write(profileBytes), profileBytes.size());
    profile.flush();
    QSignalSpy importSpy(&sets, &StudySets::importFinished);
    const auto importJob = sets.importProfile(QUrl::fromLocalFile(profile.fileName()));
    QVERIFY(importJob != 0);
    QTRY_COMPARE_WITH_TIMEOUT(importSpy.count(), 1, 5000);
    const auto imported = importSpy.takeFirst();
    QCOMPARE(imported.at(0).toULongLong(), importJob);
    QVERIFY(imported.at(1).toMap().value(QStringLiteral("ok")).toBool());
    QTRY_VERIFY_WITH_TIMEOUT(!sets.busy() && sets.count() == 2, 5000);
}

void DesktopUnits::controllersRefuseWithoutWorkspace() {
    KernelWorker worker;
    Workspace workspace(&worker);
    Exam exam(&worker, &workspace);
    exam.configure(QVariantMap{{QStringLiteral("count"), 5}});
    exam.start();
    QVERIFY(!exam.active());
    QVERIFY(!exam.busy());
    QVERIFY(!exam.error().isEmpty());

    Transfer transfer(&worker, &workspace);
    transfer.importUrl(QUrl(QStringLiteral("https://example.invalid/questions.json")));
    QVERIFY(!transfer.busy());
    QVERIFY(!transfer.error().isEmpty());

    Analytics analytics(&worker, &workspace);
    analytics.load();
    QVERIFY(!analytics.busy());
    QCOMPARE(analytics.graded(), 0);
}

QTEST_GUILESS_MAIN(DesktopUnits)
#include "units.moc"
