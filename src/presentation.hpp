#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace hasu {

// Read-only presentation of an original imported record. Kernel stores the
// caller's record verbatim and does not expose its derived projection outside
// an examination, so Desktop renders the preserved content itself. This helper
// never decides correctness, eligibility or scoring; it only chooses labels
// from fields that are already present in the user's own file.
struct Presentation {
    QString title;
    QString body;
    QString type;
    QString exam;
    QString section;
    QString topic;
    QStringList choices;
    bool hasChoices = false;
    QString search;
};

Presentation present(const QJsonObject &record);

} // namespace hasu
