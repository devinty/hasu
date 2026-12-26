#include "question_bank.hpp"

#include "kernel_worker.hpp"
#include "workspace.hpp"

#include <QJsonObject>
#include <QJsonParseError>
#include <QSet>
#include <initializer_list>
#include <limits>

namespace {

QString normalizedAlias(QString key) {
    QString normalized;
    normalized.reserve(key.size());
    for (const auto character : key) {
        if (character.isLetterOrNumber())
            normalized.append(character.toLower());
    }
    return normalized;
}

QString aliasKey(const QJsonObject &object, std::initializer_list<const char *> aliases,
                 const QString &fallback) {
    for (const auto *alias : aliases) {
        const auto expected = QLatin1String(alias);
        for (auto it = object.begin(); it != object.end(); ++it) {
            if (normalizedAlias(it.key()) == expected)
                return it.key();
        }
    }
    return fallback;
}

QJsonValue aliasValue(const QJsonObject &object, std::initializer_list<const char *> aliases) {
    const auto key = aliasKey(object, aliases, {});
    return key.isEmpty() ? QJsonValue{} : object.value(key);
}

QString textValue(const QJsonValue &value) {
    if (value.isString())
        return value.toString();
    if (value.isObject()) {
        const auto text = aliasValue(value.toObject(), {"text", "value", "label", "title",
                                                       "content", "answer", "html"});
        return text.isString() ? text.toString() : QString{};
    }
    return value.toString();
}

QString jsonValueText(const QJsonValue &value) {
    if (value.isUndefined())
        return {};
    QJsonArray wrapper;
    wrapper.append(value);
    const auto encoded = QJsonDocument(wrapper).toJson(QJsonDocument::Compact);
    return QString::fromUtf8(encoded.mid(1, encoded.size() - 2));
}

bool parseJsonValue(const QString &text, QJsonValue *value, QString *error) {
    QJsonParseError parseError;
    QByteArray wrapped{"["};
    wrapped.append(text.toUtf8());
    wrapped.append(']');
    const auto document = QJsonDocument::fromJson(wrapped, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()
        || document.array().size() != 1) {
        if (error)
            *error = QObject::tr("Enter one valid JSON value.");
        return false;
    }
    *value = document.array().first();
    return true;
}

void setTextAlias(QJsonObject *object, std::initializer_list<const char *> aliases,
                  const QString &fallback, const QString &text) {
    const auto key = aliasKey(*object, aliases, fallback);
    auto existing = object->value(key);
    if (existing.isObject()) {
        auto nested = existing.toObject();
        const auto nestedKey = aliasKey(nested, {"text", "value", "label", "title", "content",
                                                 "answer", "html"}, QStringLiteral("text"));
        nested.insert(nestedKey, text);
        object->insert(key, nested);
    } else {
        object->insert(key, text);
    }
}

void setTextAliasIfChanged(QJsonObject *object, std::initializer_list<const char *> aliases,
                           const QString &fallback, const QString &text) {
    const auto key = aliasKey(*object, aliases, {});
    if (key.isEmpty()) {
        if (!text.isEmpty())
            setTextAlias(object, aliases, fallback, text);
        return;
    }
    if (textValue(object->value(key)) != text)
        setTextAlias(object, aliases, fallback, text);
}

void setJsonAlias(QJsonObject *object, std::initializer_list<const char *> aliases,
                  const QString &fallback, const QJsonValue &value) {
    object->insert(aliasKey(*object, aliases, fallback), value);
}

} // namespace

QuestionBank::QuestionBank(KernelWorker *worker, Workspace *workspace, QObject *parent)
    : QAbstractListModel(parent), worker_(worker), workspace_(workspace) {
    connect(worker_, &KernelWorker::finished, this,
            [this](quint64 id, bool ok, const QJsonDocument &document, const QString &error) {
                if (id == revisionJob_) {
                    revisionJob_ = 0;
                    if (ok) {
                        revisionHistory_.clear();
                        for (const auto &value : document.array()) {
                            auto revision = value.toObject();
                            const auto question = revision.value(QStringLiteral("question")).toObject();
                            revision.remove(QStringLiteral("question"));
                            revision.insert(
                                    QStringLiteral("sourceJson"),
                                    QString::fromUtf8(QJsonDocument(question).toJson(
                                            QJsonDocument::Indented)));
                            revisionHistory_.append(revision.toVariantMap());
                        }
                    } else {
                        error_ = error;
                    }
                    emit changed();
                    return;
                }
                if (id == mutationJob_) {
                    mutationJob_ = 0;
                    busy_ = false;
                    emit busyChanged();
                    if (!ok) {
                        error_ = error;
                        emit changed();
                        emit mutationFinished(id, false, error);
                        loadPage();
                        error_ = error;
                        emit changed();
                        return;
                    }
                    error_.clear();
                    pageCursors_ = {0};
                    pageCursorIndex_ = 0;
                    canNextPage_ = false;
                    nextCursor_ = 0;
                    workspace_->refreshSummary();
                    loadPage();
                    emit mutationFinished(id, true, {});
                    return;
                }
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
                const auto page = document.object();
                const auto next = page.value(QStringLiteral("next"));
                canNextPage_ = next.isDouble() || next.isString();
                if (canNextPage_)
                    nextCursor_ = next.toInteger();
                setRows(page.value(QStringLiteral("items")).toArray());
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
    case RevisionRole:
        return entry.revision;
    case RowIdRole:
        return QString::number(entry.row);
    case SourceJsonRole:
        return QString::fromUtf8(QJsonDocument(entry.record).toJson(QJsonDocument::Indented));
    case DeletedRole:
        return entry.deleted;
    default:
        return {};
    }
}

QHash<int, QByteArray> QuestionBank::roleNames() const {
    return {{RowRole, "row"},             {TitleRole, "title"},      {BodyRole, "body"},
            {TypeRole, "type"},           {ExamRole, "exam"},        {SectionRole, "section"},
            {TopicRole, "topic"},         {ChoicesRole, "choices"},  {HasChoicesRole, "hasChoices"},
            {RecordRole, "record"},       {SearchRole, "search"},    {RevisionRole, "revision"},
            {RowIdRole, "rowId"},         {SourceJsonRole, "sourceJson"},
            {DeletedRole, "deleted"}};
}

void QuestionBank::load() {
    loadPage();
}

void QuestionBank::setFilters(const QVariantMap &filters) {
    QJsonObject candidate;
    for (const auto &key : {QStringLiteral("search"), QStringLiteral("section"),
                            QStringLiteral("topic"), QStringLiteral("exam"),
                            QStringLiteral("type"), QStringLiteral("study")}) {
        const auto value = filters.value(key).toString().trimmed();
        if (!value.isEmpty())
            candidate.insert(key, value);
    }
    if (filters.value(QStringLiteral("contains")).toBool() && candidate.contains("search"))
        candidate.insert(QStringLiteral("contains"), true);
    if (filters.value(QStringLiteral("deleted")).toBool())
        candidate.insert(QStringLiteral("deleted"), true);
    if (candidate == filters_)
        return;
    filters_ = candidate;
    pageCursors_ = {0};
    pageCursorIndex_ = 0;
    canNextPage_ = false;
    nextCursor_ = 0;
    loadPage();
}

void QuestionBank::setDeletedOnly(bool deleted) {
    auto filters = filters_.toVariantMap();
    filters.insert(QStringLiteral("deleted"), deleted);
    setFilters(filters);
}

void QuestionBank::nextPage() {
    if (busy_ || !canNextPage_)
        return;
    if (pageCursorIndex_ + 1 < pageCursors_.size())
        pageCursors_.resize(pageCursorIndex_ + 1);
    pageCursors_.append(nextCursor_);
    ++pageCursorIndex_;
    loadPage();
}

void QuestionBank::previousPage() {
    if (busy_ || pageCursorIndex_ <= 0)
        return;
    --pageCursorIndex_;
    loadPage();
}

void QuestionBank::loadPage() {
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
    auto request = filters_;
    request.insert(QStringLiteral("limit"), 100);
    if (pageCursorIndex_ > 0)
        request.insert(QStringLiteral("after"), pageCursors_.at(pageCursorIndex_));
    job_ = worker_->submit(KernelWorker::Task::Bank, workspace_->path(),
                           QJsonDocument(request));
}

void QuestionBank::reset() {
    if (job_) {
        worker_->cancel(job_);
        job_ = 0;
    }
    if (revisionJob_) {
        worker_->cancel(revisionJob_);
        revisionJob_ = 0;
    }
    if (mutationJob_) {
        worker_->cancel(mutationJob_);
        mutationJob_ = 0;
    }
    busy_ = false;
    loaded_ = false;
    filters_ = {};
    pageCursors_ = {0};
    pageCursorIndex_ = 0;
    nextCursor_ = 0;
    canNextPage_ = false;
    revisionHistory_.clear();
    error_.clear();
    setRows({});
    emit busyChanged();
    emit loadedChanged();
}

bool QuestionBank::parseRowId(const QString &value, qint64 *row) const {
    bool ok = false;
    const auto parsed = value.toLongLong(&ok);
    if (!ok || parsed <= 0)
        return false;
    *row = parsed;
    return true;
}

void QuestionBank::loadRevisions(const QString &rowId) {
    qint64 row = 0;
    if (!workspace_ || !workspace_->isOpen() || !parseRowId(rowId, &row)) {
        error_ = tr("Choose a question before opening its revision history.");
        emit changed();
        return;
    }
    if (revisionJob_)
        worker_->cancel(revisionJob_);
    revisionHistory_.clear();
    revisionRow_ = row;
    revisionJob_ = worker_->submitCall(
            QStringLiteral("question.revisions"), workspace_->path(),
            QJsonDocument(QJsonObject{{QStringLiteral("row"), QJsonValue(row)}}));
    emit changed();
}

QVariantMap QuestionBank::editorFields(const QString &rowId) const {
    qint64 row = 0;
    if (!parseRowId(rowId, &row))
        return {};
    const auto found = rowIndex_.constFind(row);
    if (found == rowIndex_.constEnd())
        return {};
    const auto &entry = rows_.at(found.value());
    const auto &record = entry.record;
    const auto sourcePrompt = aliasValue(record, {"prompt", "question", "questiontext",
                                                  "questionbody", "stem", "statement", "text"});
    const auto choices = aliasValue(record, {"choices", "options", "alternatives", "answers",
                                             "responses", "answerchoices", "answeroptions"});
    const auto answer = aliasValue(
            record, {"correctindices", "correctindexes", "answerindices", "correctindex",
                     "answerindex", "correctoptionindex", "correct", "correctanswers",
                     "correctanswer", "answer", "key", "correctoption", "solution",
                     "correctanswertext", "correctanswertexts"});
    return {{QStringLiteral("rowId"), QString::number(entry.row)},
            {QStringLiteral("revision"), entry.revision},
            {QStringLiteral("prompt"), textValue(sourcePrompt)},
            {QStringLiteral("scenario"),
             textValue(aliasValue(record, {"scenario", "passage", "context", "casestudy",
                                           "stimulus"})).trimmed().isEmpty()
                     ? entry.view.body
                     : textValue(aliasValue(record, {"scenario", "passage", "context",
                                                     "casestudy", "stimulus"}))},
            {QStringLiteral("type"), entry.view.type},
            {QStringLiteral("exam"),
             textValue(aliasValue(record, {"exam", "examname", "testname"})).trimmed().isEmpty()
                     ? entry.view.exam
                     : textValue(aliasValue(record, {"exam", "examname", "testname"}))},
            {QStringLiteral("section"),
             textValue(aliasValue(record, {"section", "domain", "category", "subject"}))
                             .trimmed().isEmpty()
                     ? entry.view.section
                     : textValue(aliasValue(record, {"section", "domain", "category", "subject"}))},
            {QStringLiteral("topic"),
             textValue(aliasValue(record, {"topic", "module"})).trimmed().isEmpty()
                     ? entry.view.topic
                     : textValue(aliasValue(record, {"topic", "module"}))},
            {QStringLiteral("choicesJson"), jsonValueText(choices)},
            {QStringLiteral("answerJson"), jsonValueText(answer)},
            {QStringLiteral("sourceJson"),
             QString::fromUtf8(QJsonDocument(record).toJson(QJsonDocument::Indented))}};
}

quint64 QuestionBank::reviseQuestionFields(const QString &rowId, int revision,
                                           const QVariantMap &fields) {
    qint64 row = 0;
    if (!workspace_ || !workspace_->isOpen() || !parseRowId(rowId, &row) || revision <= 0) {
        error_ = tr("Choose a valid question revision to edit.");
        emit changed();
        return 0;
    }
    const auto found = rowIndex_.constFind(row);
    if (found == rowIndex_.constEnd()) {
        error_ = tr("This question is no longer on the current page. Refresh and select it again.");
        emit changed();
        return 0;
    }

    auto question = rows_.at(found.value()).record;
    const auto updateField = [&question, &fields](
                                     std::initializer_list<const char *> aliases,
                                     const QString &fallback, const QString &field,
                                     const QString &effectiveValue) {
        const auto text = fields.value(field).toString();
        const auto current = aliasValue(question, aliases);
        if (text == effectiveValue && textValue(current).trimmed().isEmpty())
            return;
        setTextAliasIfChanged(&question, aliases, fallback, text);
    };
    const auto &entry = rows_.at(found.value());
    updateField({"prompt", "question", "questiontext", "questionbody", "stem", "statement",
                 "text"}, QStringLiteral("prompt"), QStringLiteral("prompt"),
                textValue(aliasValue(question, {"prompt", "question", "questiontext",
                                                "questionbody", "stem", "statement", "text"})));
    updateField({"scenario", "passage", "context", "casestudy", "stimulus"},
                QStringLiteral("scenario"), QStringLiteral("scenario"), entry.view.body);
    updateField({"exam", "examname", "testname"}, QStringLiteral("exam"),
                QStringLiteral("exam"), entry.view.exam);
    updateField({"section", "domain", "category", "subject"}, QStringLiteral("section"),
                QStringLiteral("section"), entry.view.section);
    updateField({"topic", "module"}, QStringLiteral("topic"), QStringLiteral("topic"),
                entry.view.topic);

    const auto choicesText = fields.value(QStringLiteral("choicesJson")).toString().trimmed();
    if (!choicesText.isEmpty()) {
        QJsonValue choices;
        if (!parseJsonValue(choicesText, &choices, &error_)) {
            emit changed();
            return 0;
        }
        if (!choices.isArray() && !choices.isObject()) {
            error_ = tr("Choices must be a JSON array or object.");
            emit changed();
            return 0;
        }
        setJsonAlias(&question, {"choices", "options", "alternatives", "answers", "responses",
                                 "answerchoices", "answeroptions"},
                     QStringLiteral("choices"), choices);
    }

    const auto answerText = fields.value(QStringLiteral("answerJson")).toString().trimmed();
    if (!answerText.isEmpty()) {
        QJsonValue answer;
        if (!parseJsonValue(answerText, &answer, &error_)) {
            emit changed();
            return 0;
        }
        setJsonAlias(&question,
                     {"correctindices", "correctindexes", "answerindices", "correctindex",
                      "answerindex", "correctoptionindex", "correct", "correctanswers",
                      "correctanswer", "answer", "key", "correctoption", "solution",
                      "correctanswertext", "correctanswertexts"},
                     QStringLiteral("correct"), answer);
    }
    return submitRevision(row, revision, question);
}

quint64 QuestionBank::reviseQuestion(const QString &rowId, int revision,
                                     const QString &sourceJson) {
    qint64 row = 0;
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(sourceJson.toUtf8(), &parseError);
    if (!workspace_ || !workspace_->isOpen() || !parseRowId(rowId, &row)
        || revision <= 0 || !document.isObject()) {
        error_ = !document.isObject()
                         ? tr("The edited question must be a JSON object.")
                         : tr("Choose a valid question revision to edit.");
        emit changed();
        return 0;
    }
    const auto found = rowIndex_.constFind(row);
    if (found != rowIndex_.constEnd()) {
        const auto &original = rows_.at(found.value()).record;
        const auto replacement = document.object();
        for (const auto &key : {QStringLiteral("id"), QStringLiteral("uid")}) {
            if (original.contains(key) && original.value(key) != replacement.value(key)) {
                error_ = tr("Keep the original question identifier unchanged.");
                emit changed();
                return 0;
            }
        }
    }
    return submitRevision(row, revision, document.object());
}

quint64 QuestionBank::submitRevision(qint64 row, int revision, const QJsonObject &question) {
    if (mutationJob_)
        return mutationJob_;
    const QJsonObject request{{QStringLiteral("row"), QJsonValue(row)},
                              {QStringLiteral("revision"), revision},
                              {QStringLiteral("question"), question}};
    mutationRow_ = row;
    mutationRevision_ = revision;
    busy_ = true;
    error_.clear();
    emit busyChanged();
    emit changed();
    mutationJob_ = worker_->submitCall(QStringLiteral("question.revise"), workspace_->path(),
                                       QJsonDocument(request));
    return mutationJob_;
}

quint64 QuestionBank::setDeleted(const QString &rowId, int revision, bool deleted) {
    qint64 row = 0;
    if (!workspace_ || !workspace_->isOpen() || !parseRowId(rowId, &row) || revision <= 0) {
        error_ = tr("Choose a valid question revision first.");
        emit changed();
        return 0;
    }
    if (mutationJob_)
        return mutationJob_;
    mutationRow_ = row;
    mutationRevision_ = revision;
    busy_ = true;
    error_.clear();
    emit busyChanged();
    emit changed();
    mutationJob_ = worker_->submitCall(
            deleted ? QStringLiteral("question.delete") : QStringLiteral("question.restore"),
            workspace_->path(),
            QJsonDocument(QJsonObject{{QStringLiteral("row"), QJsonValue(row)},
                                      {QStringLiteral("revision"), revision}}));
    return mutationJob_;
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
        entry.revision = object.value(QStringLiteral("revision")).toInt();
        entry.deleted = deletedOnly();
        entry.record = object.value(QStringLiteral("question")).toObject();
        entry.context = object.value(QStringLiteral("context")).toObject();
        entry.view = hasu::present(entry.record);
        if (entry.view.exam.isEmpty())
            entry.view.exam = entry.context.value(QStringLiteral("exam")).toString();
        if (entry.view.section.isEmpty())
            entry.view.section = entry.context.value(QStringLiteral("section")).toString();
        if (entry.view.topic.isEmpty())
            entry.view.topic = entry.context.value(QStringLiteral("topic")).toString();
        if (entry.view.body.isEmpty())
            entry.view.body = entry.context.value(QStringLiteral("scenario")).toString();
        QStringList searchParts{entry.view.title, entry.view.body, entry.view.type,
                                entry.view.exam, entry.view.section, entry.view.topic};
        searchParts.append(entry.view.choices);
        entry.view.search =
                searchParts.join(QLatin1Char(' ')).toCaseFolded();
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
            {QStringLiteral("rowId"), QString::number(entry.row)},
            {QStringLiteral("revision"), entry.revision},
            {QStringLiteral("deleted"), entry.deleted},
            {QStringLiteral("title"), entry.view.title},
            {QStringLiteral("body"), entry.view.body},
            {QStringLiteral("type"), entry.view.type},
            {QStringLiteral("exam"), entry.view.exam},
            {QStringLiteral("section"), entry.view.section},
            {QStringLiteral("topic"), entry.view.topic},
            {QStringLiteral("choices"), entry.view.choices},
            {QStringLiteral("hasChoices"), entry.view.hasChoices},
            {QStringLiteral("record"), entry.record.toVariantMap()},
            {QStringLiteral("sourceJson"), QString::fromUtf8(
                                                    QJsonDocument(entry.record)
                                                            .toJson(QJsonDocument::Indented))}};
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

void BankFilter::setType(const QString &value) {
    if (value == type_)
        return;
    type_ = value;
    invalidateFilter();
    emit changed();
}

void BankFilter::setFacets(const QString &section, const QString &topic, const QString &exam,
                           const QString &type) {
    const auto normalizedSection = section == QStringLiteral("All sections") ? QString() : section;
    const auto normalizedTopic = topic == QStringLiteral("All topics") ? QString() : topic;
    const auto normalizedExam = exam == QStringLiteral("All exams") ? QString() : exam;
    if (normalizedSection == section_ && normalizedTopic == topic_ && normalizedExam == exam_
        && type == type_)
        return;
    section_ = normalizedSection;
    topic_ = normalizedTopic;
    exam_ = normalizedExam;
    type_ = type;
    invalidateFilter();
    emit changed();
}

void BankFilter::clearFilters() {
    if (search_.isEmpty() && section_.isEmpty() && topic_.isEmpty() && exam_.isEmpty()
        && type_.isEmpty())
        return;
    search_.clear();
    section_.clear();
    topic_.clear();
    exam_.clear();
    type_.clear();
    invalidateFilter();
    emit changed();
}

bool BankFilter::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const {
    if (serverFiltering_)
        return true;
    const auto index = sourceModel()->index(sourceRow, 0, sourceParent);
    if (!search_.isEmpty() && !index.data(QuestionBank::SearchRole).toString().contains(search_.toCaseFolded()))
        return false;
    if (!section_.isEmpty() && index.data(QuestionBank::SectionRole).toString() != section_)
        return false;
    if (!topic_.isEmpty() && index.data(QuestionBank::TopicRole).toString() != topic_)
        return false;
    if (!exam_.isEmpty() && index.data(QuestionBank::ExamRole).toString() != exam_)
        return false;
    if (!type_.isEmpty() && index.data(QuestionBank::TypeRole).toString() != type_)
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
