#include "question_bank.hpp"

#include "kernel_worker.hpp"
#include "workspace.hpp"

#include <QJsonObject>
#include <QSet>

QuestionBank::QuestionBank(KernelWorker *worker, const Workspace *workspace, QObject *parent)
    : QAbstractListModel(parent), worker_(worker), workspace_(workspace) {
    connect(worker_, &KernelWorker::finished, this,
            [this](quint64 id, bool ok, const QJsonDocument &document, const QString &error) {
                if (id != job_)
                    return;
                job_ = 0;
                busy_ = false;
                emit busyChanged();
                if (!ok) {
                    error_ = error;
                    emit changed();
                    return;
                }
                error_.clear();
                setRows(document.array());
                loaded_ = true;
                emit loadedChanged();
                emit changed();
            });
    connect(workspace_, &Workspace::closed, this, &QuestionBank::reset);
}

int QuestionBank::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : rows_.size();
}

QVariant QuestionBank::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rows_.size())
        return {};
    const auto &entry = rows_.at(index.row());
    switch (role) {
    case RowRole:
        return QVariant::fromValue<qlonglong>(entry.row);
    case TitleRole:
        return entry.view.title;
    case BodyRole:
        return entry.view.body;
    case TypeRole:
        return entry.view.type;
    case ExamRole:
        return entry.view.exam;
    case SectionRole:
        return entry.view.section;
    case TopicRole:
        return entry.view.topic;
    case ChoicesRole:
        return entry.view.choices;
    case HasChoicesRole:
        return entry.view.hasChoices;
    case RecordRole:
        return entry.record.toVariantMap();
    case SearchRole:
        return entry.view.search;
    default:
        return {};
    }
}

QHash<int, QByteArray> QuestionBank::roleNames() const {
    return {{RowRole, "row"},       {TitleRole, "title"},       {BodyRole, "body"},
            {TypeRole, "type"},     {ExamRole, "exam"},         {SectionRole, "section"},
            {TopicRole, "topic"},   {ChoicesRole, "choices"},   {HasChoicesRole, "hasChoices"},
            {RecordRole, "record"}, {SearchRole, "search"}};
}

void QuestionBank::load() {
    if (job_) {
        worker_->cancel(job_);
        job_ = 0;
    }
    if (!workspace_ || workspace_->path().isEmpty()) {
        setRows({});
        loaded_ = true;
        emit loadedChanged();
        return;
    }
    busy_ = true;
    error_.clear();
    emit busyChanged();
    emit changed();
    job_ = worker_->submit(KernelWorker::Task::Bank, workspace_->path());
}

void QuestionBank::reset() {
    if (job_) {
        worker_->cancel(job_);
        job_ = 0;
    }
    busy_ = false;
    loaded_ = false;
    error_.clear();
    setRows({});
    emit busyChanged();
    emit loadedChanged();
}

void QuestionBank::setRows(const QJsonArray &rows) {
    beginResetModel();
    rows_.clear();
    rowIndex_.clear();
    rows_.reserve(rows.size());
    for (const auto &value : rows) {
        const auto object = value.toObject();
        Entry entry;
        entry.row = object.value(QStringLiteral("row")).toInteger();
        entry.record = object.value(QStringLiteral("question")).toObject();
        entry.view = hasu::present(entry.record);
        rowIndex_.insert(entry.row, rows_.size());
        rows_.append(entry);
    }
    rebuildFacets();
    endResetModel();
    emit changed();
}

void QuestionBank::rebuildFacets() {
    QSet<QString> sections, topics, exams, types;
    QHash<QString, int> sectionCounts;
    int unassigned = 0;
    for (const auto &entry : rows_) {
        if (!entry.view.section.isEmpty()) {
            sections.insert(entry.view.section);
            sectionCounts[entry.view.section] += 1;
        } else {
            ++unassigned;
        }
        if (!entry.view.topic.isEmpty())
            topics.insert(entry.view.topic);
        if (!entry.view.exam.isEmpty())
            exams.insert(entry.view.exam);
        if (!entry.view.type.isEmpty())
            types.insert(entry.view.type);
    }
    auto sorted = [](QSet<QString> set) {
        auto list = QStringList(set.begin(), set.end());
        list.sort(Qt::CaseInsensitive);
        return list;
    };
    sections_ = sorted(sections);
    topics_ = sorted(topics);
    exams_ = sorted(exams);
    types_ = sorted(types);
    QVariantMap counts;
    for (auto it = sectionCounts.begin(); it != sectionCounts.end(); ++it)
        counts.insert(it.key(), it.value());
    sectionCounts_ = counts;
    unassigned_ = unassigned;
}

QVariantMap QuestionBank::at(int index) const {
    if (index < 0 || index >= rows_.size())
        return {};
    const auto &entry = rows_.at(index);
    return {{QStringLiteral("row"), QVariant::fromValue<qlonglong>(entry.row)},
            {QStringLiteral("title"), entry.view.title},
            {QStringLiteral("body"), entry.view.body},
            {QStringLiteral("type"), entry.view.type},
            {QStringLiteral("exam"), entry.view.exam},
            {QStringLiteral("section"), entry.view.section},
            {QStringLiteral("topic"), entry.view.topic},
            {QStringLiteral("choices"), entry.view.choices},
            {QStringLiteral("hasChoices"), entry.view.hasChoices},
            {QStringLiteral("record"), entry.record.toVariantMap()}};
}

QVariantMap QuestionBank::recordForRow(qint64 row) const {
    const auto found = rowIndex_.constFind(row);
    if (found == rowIndex_.constEnd())
        return {};
    return rows_.at(found.value()).record.toVariantMap();
}

QVariantMap QuestionBank::presentedForRow(qint64 row) const {
    const auto found = rowIndex_.constFind(row);
    if (found == rowIndex_.constEnd())
        return {};
    return at(found.value());
}

BankFilter::BankFilter(QObject *parent) : QSortFilterProxyModel(parent) {
    setDynamicSortFilter(true);
    connect(this, &QAbstractItemModel::rowsInserted, this, &BankFilter::countChanged);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &BankFilter::countChanged);
    connect(this, &QAbstractItemModel::modelReset, this, &BankFilter::countChanged);
    connect(this, &QAbstractItemModel::layoutChanged, this, &BankFilter::countChanged);
}

void BankFilter::setSearch(const QString &value) {
    if (value == search_)
        return;
    search_ = value;
    invalidateFilter();
    emit changed();
}

void BankFilter::setSection(const QString &value) {
    const auto normalized = value == QStringLiteral("All sections") ? QString() : value;
    if (normalized == section_)
        return;
    section_ = normalized;
    invalidateFilter();
    emit changed();
}

void BankFilter::setTopic(const QString &value) {
    const auto normalized = value == QStringLiteral("All topics") ? QString() : value;
    if (normalized == topic_)
        return;
    topic_ = normalized;
    invalidateFilter();
    emit changed();
}

void BankFilter::setExam(const QString &value) {
    const auto normalized = value == QStringLiteral("All exams") ? QString() : value;
    if (normalized == exam_)
        return;
    exam_ = normalized;
    invalidateFilter();
    emit changed();
}

void BankFilter::clearFilters() {
    setSearch({});
    setSection({});
    setTopic({});
    setExam({});
}

bool BankFilter::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const {
    const auto index = sourceModel()->index(sourceRow, 0, sourceParent);
    if (!search_.isEmpty() && !index.data(QuestionBank::SearchRole).toString().contains(search_.toCaseFolded()))
        return false;
    if (!section_.isEmpty() && index.data(QuestionBank::SectionRole).toString() != section_)
        return false;
    if (!topic_.isEmpty() && index.data(QuestionBank::TopicRole).toString() != topic_)
        return false;
    if (!exam_.isEmpty() && index.data(QuestionBank::ExamRole).toString() != exam_)
        return false;
    return true;
}

QVariantMap BankFilter::at(int row) const {
    const auto sourceIndex = mapToSource(index(row, 0));
    if (!sourceIndex.isValid())
        return {};
    if (auto *bank = qobject_cast<QuestionBank *>(sourceModel()))
        return bank->at(sourceIndex.row());
    return {};
}
