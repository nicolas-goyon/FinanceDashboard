#ifndef FINANCEDASHBOARD_CONTROLLERS_CASHFLOW_REGULAROPERATIONSCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_CASHFLOW_REGULAROPERATIONSCONTROLLER_H

#include "calc/RegularCalc.h"
#include "models/Account.h"
#include "models/Transaction.h"
#include "utils/StatusMessage.h"

#include <QHash>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <QtQml/qqml.h>

// ── RegularOperationsController ──────────────────────────────────────────────
//
// Backs qml/pages/RegularOperationsPage.qml: the payments of the current
// accounts that come back (subscriptions, bills, income, automatic transfers),
// and their weight in a month. RegularCalc finds them; the user confirms or
// refuses each one. TransactionTable uses it too, to mark the rows and to set
// the rhythm of an operation by hand.
//
//   suggestions: the series that the user has not answered yet.
//   groups:      the confirmed operations by kind, with the total of a month.
//   kpis:        the subscriptions, all the regular expenses, their share of
//                the usual income. An operation that has stopped, or of an
//                account outside the net worth, is not in them.
//
// Data shape:
//   suggestions: [{ name, account, rhythm, detail, amountText, kind, credit }]
//   groups: [{ kind, title, totalText, rows: [{ id, name, account, kind,
//              credit, periodMonths, rhythm, lastText, nextText, amountText,
//              monthText, active, counted }] }]
class RegularOperationsController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QVariantList suggestions READ suggestions NOTIFY changed)
    Q_PROPERTY(int suggestionCount READ suggestionCount NOTIFY changed)
    Q_PROPERTY(QVariantList groups READ groups NOTIFY changed)
    Q_PROPERTY(QVariantList kpis READ kpis NOTIFY changed)
    // { text, warning }: the accounts in another currency (NetWorthScope::note()).
    Q_PROPERTY(QVariantMap rateNote READ rateNote NOTIFY changed)
    // [{ value, label }]: the rhythms, in months.
    Q_PROPERTY(QVariantList rhythms READ rhythms CONSTANT)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)
    Q_PROPERTY(QString statusLevel READ statusLevel NOTIFY statusChanged)

public:
    explicit RegularOperationsController(QObject* parent = nullptr);

    [[nodiscard]] QVariantList suggestions() const { return m_suggestions; }
    [[nodiscard]] int suggestionCount() const { return static_cast<int>(m_suggestions.size()); }
    [[nodiscard]] QVariantList groups() const { return m_groups; }
    [[nodiscard]] QVariantList kpis() const { return m_kpis; }
    [[nodiscard]] QVariantMap rateNote() const { return m_rateNote; }
    [[nodiscard]] QVariantList rhythms() const;
    [[nodiscard]] QString statusText() const { return m_status.text(); }
    [[nodiscard]] QString statusLevel() const { return m_status.variant(); }

    // Reads the database again. The page calls it when it opens.
    Q_INVOKABLE void reload();

    // Index into suggestions(). `kind`: Data::regularKindToDb().
    Q_INVOKABLE bool confirm(int index, const QString& kind);
    Q_INVOKABLE bool refuse(int index);
    // With the kind that the app suggests.
    Q_INVOKABLE int confirmAll();

    Q_INVOKABLE bool change(int operationId, const QString& name, const QString& kind, int periodMonths);
    // Not a regular operation any more. The app does not suggest it again.
    Q_INVOKABLE bool stop(int operationId);

    // { "<transactions.id>": months } for the rows of the confirmed operations.
    Q_INVOKABLE [[nodiscard]] QVariantMap periodsByRow() const;
    // The rhythm of the operation that this row belongs to. 0: not regular. A
    // yearly payment seen only once is marked this way.
    Q_INVOKABLE bool setRhythmOfRow(int transactionId, int periodMonths);

signals:
    void changed();
    void statusChanged();

private:
    [[nodiscard]] Data::RegularKind guessKind(const Data::Transaction& row, bool transfer) const;
    [[nodiscard]] static QString rhythmText(int periodMonths);
    [[nodiscard]] const RegularCalc::Series* seriesOf(int operationId) const;
    bool save(const Data::RegularOperation& operation, const QString& success);

    QVector<RegularCalc::Series> m_found;     // the same order as m_suggestions
    QVector<RegularCalc::Series> m_confirmed;
    QVector<Data::RegularOperation> m_known;  // the refused ones too
    QHash<int, Data::Transaction> m_rows;     // by transactions.id
    QVariantList m_suggestions;
    QVariantList m_groups;
    QVariantList m_kpis;
    QVariantMap m_rateNote;
    StatusMessage m_status;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_CASHFLOW_REGULAROPERATIONSCONTROLLER_H
