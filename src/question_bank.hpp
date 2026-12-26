#pragma once

#include "presentation.hpp"

#include <QAbstractListModel>
#include <QHash>
#include <QJsonArray>
#include <QSortFilterProxyModel>
#include <QStringList>
#include <QVector>

class KernelWorker;
class Workspace;

// Paginated view of Kernel question records. Kernel remains authoritative for
// filtering, revisions, visibility and assessment projections.
class QuestionBank : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(int pageNumber READ pageNumber NOTIFY changed)
    Q_PROPERTY(bool canNextPage READ canNextPage NOTIFY changed)
    Q_PROPERTY(bool canPreviousPage READ canPreviousPage NOTIFY changed)
    Q_PROPERTY(bool deletedOnly READ deletedOnly NOTIFY changed)
    Q_PROPERTY(QVariantList revisionHistory READ revisionHistory NOTIFY changed)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QStringList sections READ sections NOTIFY changed)
    Q_PROPERTY(QStringList topics READ topics NOTIFY changed)
    Q_PROPERTY(QStringList exams READ exams NOTIFY changed)
    Q_PROPERTY(QStringList types READ types NOTIFY changed)
    Q_PROPERTY(QVariantMap sectionCounts READ sectionCounts NOTIFY changed)
    Q_PROPERTY(int unassigned READ unassigned NOTIFY changed)
public:
    enum Role {
        RowRole = Qt::UserRole + 1,
        TitleRole,
        BodyRole,
        TypeRole,
        ExamRole,
        SectionRole,
        TopicRole,
        ChoicesRole,
        HasChoicesRole,
        RecordRole,
        SearchRole,
        RevisionRole,
        RowIdRole,
        SourceJsonRole,
        DeletedRole
    };
    Q_ENUM(Role)

    QuestionBank(KernelWorker *worker, Workspace *workspace, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return rows_.size(); }
    int pageNumber() const { return pageCursorIndex_ + 1; }
    bool canNextPage() const { return canNextPage_; }
    bool canPreviousPage() const { return pageCursorIndex_ > 0; }
    bool deletedOnly() const { return filters_.value(QStringLiteral("deleted")).toBool(); }
    QVariantList revisionHistory() const { return revisionHistory_; }
    bool loaded() const { return loaded_; }
    bool busy() const { return busy_; }
    QString error() const { return error_; }
    QStringList sections() const { return sections_; }
    QStringList topics() const { return topics_; }
    QStringList exams() const { return exams_; }
    QStringList types() const { return types_; }
    QVariantMap sectionCounts() const { return sectionCounts_; }
    int unassigned() const { return unassigned_; }

    Q_INVOKABLE void load();
    Q_INVOKABLE void setFilters(const QVariantMap &filters);
    Q_INVOKABLE void setDeletedOnly(bool deleted);
    Q_INVOKABLE void nextPage();
    Q_INVOKABLE void previousPage();
    Q_INVOKABLE void loadRevisions(const QString &rowId);
    Q_INVOKABLE QVariantMap editorFields(const QString &rowId) const;
    Q_INVOKABLE quint64 reviseQuestionFields(const QString &rowId, int revision,
                                             const QVariantMap &fields);
    Q_INVOKABLE quint64 reviseQuestion(const QString &rowId, int revision,
                                       const QString &sourceJson);
    Q_INVOKABLE quint64 setDeleted(const QString &rowId, int revision, bool deleted);
    Q_INVOKABLE QVariantMap at(int index) const;
    Q_INVOKABLE QVariantMap recordForRow(qint64 row) const;
    Q_INVOKABLE QVariantMap presentedForRow(qint64 row) const;
    Q_INVOKABLE void reset();

    void setRows(const QJsonArray &rows);

signals:
    void changed();
    void loadedChanged();
    void busyChanged();
    void mutationFinished(quint64 jobId, bool ok, const QString &error);

private:
    struct Entry {
        qint64 row = 0;
        int revision = 0;
        bool deleted = false;
        QJsonObject record;
        QJsonObject context;
        hasu::Presentation view;
    };

    void loadPage();
    void rebuildFacets();
    bool parseRowId(const QString &value, qint64 *row) const;
    quint64 submitRevision(qint64 row, int revision, const QJsonObject &question);

    KernelWorker *worker_;
    Workspace *workspace_;
    QVector<Entry> rows_;
    QHash<qint64, int> rowIndex_;
    QStringList sections_;
    QStringList topics_;
    QStringList exams_;
    QStringList types_;
    QVariantMap sectionCounts_;
    QVariantList revisionHistory_;
    QJsonObject filters_;
    QVector<qint64> pageCursors_{0};
    int pageCursorIndex_ = 0;
    qint64 nextCursor_ = 0;
    int unassigned_ = 0;
    QString error_;
    bool loaded_ = false;
    bool busy_ = false;
    bool canNextPage_ = false;
    quint64 job_ = 0;
    quint64 revisionJob_ = 0;
    quint64 mutationJob_ = 0;
    qint64 revisionRow_ = 0;
    qint64 mutationRow_ = 0;
    int mutationRevision_ = 0;
};

// Search and exact-label filters for the bank list. Filtering is presentation
// only; Kernel still decides examination eligibility.
class BankFilter : public QSortFilterProxyModel {
    Q_OBJECT
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY changed)
    Q_PROPERTY(QString section READ section WRITE setSection NOTIFY changed)
    Q_PROPERTY(QString topic READ topic WRITE setTopic NOTIFY changed)
    Q_PROPERTY(QString exam READ exam WRITE setExam NOTIFY changed)
    Q_PROPERTY(QString type READ type WRITE setType NOTIFY changed)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    explicit BankFilter(QObject *parent = nullptr);

    QString search() const { return search_; }
    QString section() const { return section_; }
    QString topic() const { return topic_; }
    QString exam() const { return exam_; }
    QString type() const { return type_; }

    void setSearch(const QString &value);
    void setSection(const QString &value);
    void setTopic(const QString &value);
    void setExam(const QString &value);
    void setType(const QString &value);
    void setServerFiltering(bool enabled) { serverFiltering_ = enabled; }
    Q_INVOKABLE void setFacets(const QString &section, const QString &topic,
                               const QString &exam, const QString &type);
    Q_INVOKABLE void clearFilters();

    Q_INVOKABLE QVariantMap at(int row) const;

signals:
    void changed();
    void countChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    QString search_;
    QString section_;
    QString topic_;
    QString exam_;
    QString type_;
    bool serverFiltering_ = false;
};
