#include "exam.hpp"

#include "kernel_worker.hpp"
#include "workspace.hpp"

#include <QJsonArray>
#include <QJsonValue>

Exam::Exam(KernelWorker *worker, const Workspace *workspace, QObject *parent)
    : QObject(parent), worker_(worker), workspace_(workspace) {
    tick_.setInterval(500);
    tick_.setSingleShot(false);
    connect(&tick_, &QTimer::timeout, this, [this] {
        elapsedMs_ = elapsed_.isValid() ? elapsed_.elapsed() : 0;
        emit changed();
    });

    connect(worker_, &KernelWorker::finished, this,
            [this](quint64 id, bool ok, const QJsonDocument &document, const QString &error) {
                if (id != job_)
                    return;
                job_ = 0;
                busy_ = false;
                emit busyChanged();
                if (!ok) {
                    setError(error);
                    emit failed(error);
                    return;
                }
                if (!running_ && items_.isEmpty()) {
                    const auto object = document.object();
                    const auto questions = object.value(QStringLiteral("questions")).toArray();
                    session_ = object.value(QStringLiteral("session")).toInteger();
                    if (session_ == 0 || questions.isEmpty()
                        || (reviewSession_ && reviewRows_.size() != questions.size())) {
                        setError(tr("Kernel did not deliver an examination."));
                        emit failed(error_);
                        return;
                    }
                    items_.clear();
                    items_.reserve(questions.size());
                    for (const auto &question : questions) {
                        Item item;
                        item.view = question.toObject();
                        items_.append(item);
                    }
                    index_ = 0;
                    result_.clear();
                    error_.clear();
                    running_ = true;
                    elapsed_.start();
                    elapsedMs_ = 0;
                    tick_.start();
                    emit started();
                    emit changed();
                    return;
                }
                result_ = document.object().toVariantMap();
                running_ = false;
                tick_.stop();
                elapsedMs_ = elapsed_.isValid() ? elapsed_.elapsed() : 0;
                error_.clear();
                emit sessionCompleted(session_);
                emit changed();
            });

    connect(workspace_, &Workspace::closed, this, &Exam::reset);
}

bool Exam::itemAnswered(const Item &item) const {
    if (isChoice(item))
        return !item.selection.isEmpty();
    return !item.typed.trimmed().isEmpty();
}

bool Exam::isChoice(const Item &item) const {
    return !item.view.value(QStringLiteral("choices")).toArray().isEmpty();
}

QStringList Exam::choiceLabels(const Item &item) const {
    QStringList labels;
    for (const auto &value : item.view.value(QStringLiteral("choices")).toArray()) {
        if (value.isString())
            labels.append(value.toString());
        else if (value.isObject()) {
            const auto object = value.toObject();
            labels.append(object.value(QStringLiteral("text"))
                              .toString(object.value(QStringLiteral("label")).toString()));
        }
    }
    return labels;
}

int Exam::answeredCount() const {
    int count = 0;
    for (const auto &item : items_)
        count += itemAnswered(item) ? 1 : 0;
    return count;
}

bool Exam::answeredAt(int index) const {
    if (index < 0 || index >= items_.size())
        return false;
    return itemAnswered(items_.at(index));
}

QVariantMap Exam::current() const {
    if (index_ < 0 || index_ >= items_.size())
        return {};
    const auto &item = items_.at(index_);
    auto map = item.view.toVariantMap();
    map.insert(QStringLiteral("selected"), item.selection);
    map.insert(QStringLiteral("typed"), item.typed);
    map.insert(QStringLiteral("confidence"), item.confidence);
    map.insert(QStringLiteral("position"), index_ + 1);
    map.insert(QStringLiteral("labels"), choiceLabels(item));
    map.insert(QStringLiteral("answered"), itemAnswered(item));
    if (reviewSession_ && index_ < reviewRows_.size())
        map.insert(QStringLiteral("rowId"), reviewRows_.at(index_));
    return map;
}

QVariantList Exam::delivered() const {
    QVariantList list;
    for (const auto &item : items_)
        list.append(item.view.toVariantMap());
    return list;
}

QVariantList Exam::reviewItems() const {
    QVariantList list;
    const auto states = result_.value(QStringLiteral("states")).toList();
    for (int i = 0; i < items_.size(); ++i) {
        const auto &item = items_.at(i);
        auto map = item.view.toVariantMap();
        QString answer;
        if (isChoice(item)) {
            const auto labels = choiceLabels(item);
            QStringList chosen;
            for (const auto &value : item.selection) {
                const auto choice = value.toInt();
                chosen.append(choice >= 0 && choice < labels.size() ? labels.at(choice)
                                                                    : QString::number(choice));
            }
            answer = chosen.join(QStringLiteral(", "));
        } else {
            answer = item.typed;
        }
        map.insert(QStringLiteral("answer"), answer);
        map.insert(QStringLiteral("selected"), item.selection);
        map.insert(QStringLiteral("confidence"), item.confidence);
        map.insert(QStringLiteral("state"), i < states.size() ? states.at(i) : QString());
        if (reviewSession_ && i < reviewRows_.size())
            map.insert(QStringLiteral("rowId"), reviewRows_.at(i));
        list.append(map);
    }
    return list;
}

QString Exam::settingsSummary() const {
    if (reviewSession_)
        return tr("Spaced review · %n due question(s)", "", items_.size());
    if (practice_)
        return tr("Exact-row practice · %n question(s)", "", items_.size());
    if (settings_.contains(QStringLiteral("profile")))
        return tr("Saved exam profile");
    const auto count = settings_.value(QStringLiteral("count"), 1).toInt();
    QStringList parts{tr("%n question(s)", "", count)};
    if (settings_.contains(QStringLiteral("adaptive")) && settings_.value(QStringLiteral("adaptive")).toBool())
        parts.append(tr("Adaptive order"));
    return parts.join(QStringLiteral(" · "));
}

void Exam::configure(const QVariantMap &settings) {
    settings_ = settings;
    practice_ = false;
    reviewSession_ = false;
    reviewRows_.clear();
    error_.clear();
    emit changed();
}

void Exam::start() {
    if (busy_ || running_)
        return;
    if (!workspace_->isOpen()) {
        setError(tr("Open a workspace before starting an examination."));
        return;
    }
    if (settings_.isEmpty()) {
        setError(tr("Choose an examination configuration first."));
        return;
    }
    const auto payload = QJsonDocument(QJsonObject::fromVariantMap(settings_));
    startRequest(payload, false, false);
}

void Exam::startPractice(const QVariantList &rowIds) {
    if (busy_ || running_)
        return;
    if (!workspace_->isOpen()) {
        setError(tr("Open a workspace before starting practice."));
        return;
    }
    if (rowIds.isEmpty()) {
        setError(tr("This question collection has no practice questions."));
        emit failed(error_);
        return;
    }
    reviewRows_.clear();
    QJsonArray rows;
    for (const auto &value : rowIds) {
        bool valid = false;
        const auto row = value.toString().toLongLong(&valid);
        if (!valid || row < 0) {
            setError(tr("This collection contains an invalid question row identifier."));
            emit failed(error_);
            return;
        }
        rows.append(QJsonValue(row));
    }
    settings_.clear();
    startRequest(QJsonDocument(QJsonObject{{QStringLiteral("rows"), rows}}), true, false);
}

void Exam::startReview(const QVariantList &rowIds) {
    if (busy_ || running_)
        return;
    if (!workspace_->isOpen() || rowIds.isEmpty()) {
        setError(rowIds.isEmpty() ? tr("There are no due questions to review.")
                                 : tr("Open a workspace before starting a due review."));
        emit failed(error_);
        return;
    }
    QJsonArray rows;
    QStringList reviewRows;
    for (const auto &value : rowIds) {
        const auto rowId = value.toString();
        bool valid = false;
        const auto row = rowId.toLongLong(&valid);
        if (!valid || row < 0) {
            setError(tr("The due queue contains an invalid question row identifier."));
            emit failed(error_);
            return;
        }
        rows.append(QJsonValue(row));
        reviewRows.append(rowId);
    }
    settings_.clear();
    reviewRows_ = reviewRows;
    startRequest(QJsonDocument(QJsonObject{{QStringLiteral("rows"), rows}}), true, true);
}

void Exam::startRequest(const QJsonDocument &payload, bool practice, bool reviewSession) {
    error_.clear();
    result_.clear();
    items_.clear();
    index_ = 0;
    practice_ = practice;
    reviewSession_ = reviewSession;
    if (!reviewSession_)
        reviewRows_.clear();
    busy_ = true;
    emit busyChanged();
    emit changed();
    if (practice_)
        job_ = worker_->submitCall(QStringLiteral("exam.practice"), workspace_->path(), payload);
    else
        job_ = worker_->submit(KernelWorker::Task::StartExam, workspace_->path(), payload);
}

void Exam::next() {
    if (!running_)
        return;
    if (index_ < items_.size() - 1) {
        ++index_;
        emit changed();
    }
}

void Exam::previous() {
    if (!running_)
        return;
    if (index_ > 0) {
        --index_;
        emit changed();
    }
}

void Exam::goTo(int index) {
    if (!running_ || index < 0 || index >= items_.size())
        return;
    index_ = index;
    emit changed();
}

void Exam::toggleChoice(int choice) {
    if (!running_ || index_ < 0 || index_ >= items_.size())
        return;
    auto &item = items_[index_];
    if (choice < 0 || choice >= item.view.value(QStringLiteral("choices")).toArray().size())
        return;
    const bool multiple = item.view.value(QStringLiteral("multiple")).toBool();
    if (!multiple) {
        if (item.selection.size() == 1 && item.selection.first().toInt() == choice)
            item.selection.clear();
        else
            item.selection = {choice};
    } else {
        if (item.selection.contains(choice))
            item.selection.removeAll(choice);
        else
            item.selection.append(choice);
    }
    emit changed();
}

void Exam::setTyped(const QString &text) {
    if (!running_ || index_ < 0 || index_ >= items_.size())
        return;
    items_[index_].typed = text;
    emit changed();
}

void Exam::setConfidence(const QString &confidence) {
    if (!running_ || index_ < 0 || index_ >= items_.size())
        return;
    static const QStringList allowed{QString(), QStringLiteral("Guessing"), QStringLiteral("Unsure"),
                                     QStringLiteral("Certain")};
    if (!allowed.contains(confidence))
        return;
    items_[index_].confidence = confidence;
    emit changed();
}

void Exam::submit() {
    if (busy_ || !running_ || items_.isEmpty())
        return;
    QJsonArray responses;
    for (const auto &item : items_) {
        QJsonObject response;
        if (isChoice(item)) {
            QJsonArray selection;
            for (const auto &value : item.selection)
                selection.append(value.toInt());
            response.insert(QStringLiteral("selection"), selection);
        } else {
            QJsonArray selection;
            if (!item.typed.isEmpty())
                selection.append(item.typed);
            response.insert(QStringLiteral("selection"), selection);
        }
        if (!item.confidence.isEmpty())
            response.insert(QStringLiteral("confidence"), item.confidence);
        responses.append(response);
    }
    QJsonObject payload{{QStringLiteral("session"), session_},
                        {QStringLiteral("responses"), responses}};
    busy_ = true;
    error_.clear();
    emit busyChanged();
    emit changed();
    job_ = worker_->submit(KernelWorker::Task::CompleteExam, workspace_->path(),
                           QJsonDocument(payload));
}

void Exam::reset() {
    if (job_) {
        worker_->cancel(job_);
        job_ = 0;
    }
    busy_ = false;
    emit busyChanged();
    tick_.stop();
    items_.clear();
    result_.clear();
    settings_.clear();
    practice_ = false;
    reviewSession_ = false;
    reviewRows_.clear();
    error_.clear();
    index_ = 0;
    running_ = false;
    session_ = 0;
    elapsedMs_ = 0;
    emit changed();
}

void Exam::clearError() {
    if (error_.isEmpty())
        return;
    error_.clear();
    emit changed();
}

void Exam::setError(const QString &error) {
    error_ = error;
    emit changed();
}
