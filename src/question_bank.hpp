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

// Materialised, read-only view of the Kernel question bank. Kernel ABI 1
// exposes question.list as the preserved source records, so this model renders
// those records through the presentation helper instead of re-deriving Kernel
// projections. Large banks are loaded on KernelWorker.
class QuestionBank : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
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
        SearchRole
    };
    Q_ENUM(Role)

    QuestionBank(KernelWorker *worker, const Workspace *workspace, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return rows_.size(); }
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
    Q_INVOKABLE QVariantMap at(int index) const;
    Q_INVOKABLE QVariantMap recordForRow(qint64 row) const;
    Q_INVOKABLE QVariantMap presentedForRow(qint64 row) const;
    Q_INVOKABLE void reset();

    void setRows(const QJsonArray &rows);

signals:
    void changed();
    void loadedChanged();
    void busyChanged();

private:
    struct Entry {
        qint64 row = 0;
        QJsonObject record;
        hasu::Presentation view;
    };

    void rebuildFacets();

    KernelWorker *worker_;
    const Workspace *workspace_;
    QVector<Entry> rows_;
    QHash<qint64, int> rowIndex_;
    QStringList sections_;
    QStringList topics_;
    QStringList exams_;
    QStringList types_;
    QVariantMap sectionCounts_;
    int unassigned_ = 0;
    QString error_;
    bool loaded_ = false;
    bool busy_ = false;
    quint64 job_ = 0;
};

// Search and exact-label filters for the bank list. Filtering is presentation
// only; Kernel still decides examination eligibility.
class BankFilter : public QSortFilterProxyModel {
    Q_OBJECT
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY changed)
    Q_PROPERTY(QString section READ section WRITE setSection NOTIFY changed)
    Q_PROPERTY(QString topic READ topic WRITE setTopic NOTIFY changed)
    Q_PROPERTY(QString exam READ exam WRITE setExam NOTIFY changed)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    explicit BankFilter(QObject *parent = nullptr);

    QString search() const { return search_; }
    QString section() const { return section_; }
    QString topic() const { return topic_; }
    QString exam() const { return exam_; }

    void setSearch(const QString &value);
    void setSection(const QString &value);
    void setTopic(const QString &value);
    void setExam(const QString &value);
    void clearFilters();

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
};
