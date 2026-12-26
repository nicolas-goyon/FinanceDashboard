#ifndef FINANCEDASHBOARD_CONTROLLERS_DATAENTRY_TRANSFERSCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_DATAENTRY_TRANSFERSCONTROLLER_H

#include "calc/TransferMatcher.h"
#include "models/Account.h"
#include "models/Transaction.h"
#include "utils/StatusMessage.h"

#include <QHash>
#include <QObject>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqml.h>

#include <utility>

// ── TransfersController ──────────────────────────────────────────────────────
//
// Backs qml/pages/InternalTransfersPage.qml (#207). An internal transfer is a
// move of money between two accounts of the net worth (#206): it is not
// income and not spending.
//
//   suggestions: the pairs that TransferMatcher finds in the rows that are
//                not decided yet. The user confirms or refuses each one.
//   transfers:   the confirmed transfers, newest first.
//
// Both lists are read again by refresh() (the page calls it when it opens)
// and after each answer. A row is marked by hand on the transactions page
// (AccountController::setInternalTransfer()).
//
// A form or an import proposes the pairs of what it added
// (TransferLinkDialog.qml): it calls begin() before the write, then propose().
// `suggestions` then has only the pairs with an operation added since begin().
//
// The other side of a transaction can be a buy or a sell of an investment
// account: the account is then "PEA · Air Liquide".
//
// The round-ups of payments (calc/RoundUps.h) are apart: there can be one for
// each payment. They are not in `suggestions` or `transfers`, only as counts
// and totals, with one button for all of them.
//
// Data shape:
//   suggestions: [{ dateText, amountText, fromAccount, toAccount, fromName,
//                   toName, days, exact, otherAmountText }, ...]
//                (otherAmountText: the amount that arrives, when it is not the
//                 one that leaves; else empty)
//   transfers:   [{ transferId, dateText, amountText, fromAccount, toAccount,
//                   name, complete, canStart }, ...]
//                (complete: both sides are there; canStart: a credit alone on a
//                 savings account, it can be a starting balance)
//   roundUps:    [{ accountId, accountName, savedCount, savedText, foundCount,
//                   foundText }, ...] for each account that pays them (saved:
//                the rows marked as round-ups; found: the debits that look like
//                one and are not decided)
class TransfersController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QVariantList suggestions READ suggestions NOTIFY changed)
    // The suggestions with the same amount on both sides (confirmAll()).
    Q_PROPERTY(int exactCount READ exactCount NOTIFY changed)
    Q_PROPERTY(QVariantList roundUps READ roundUps NOTIFY changed)
    // The round-ups that have their other side on another account, not linked yet.
    Q_PROPERTY(int roundUpPairCount READ roundUpPairCount NOTIFY changed)
    Q_PROPERTY(QVariantList transfers READ transfers NOTIFY changed)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)
    Q_PROPERTY(QString statusLevel READ statusLevel NOTIFY statusChanged)

public:
    explicit TransfersController(QObject* parent = nullptr);

    [[nodiscard]] QVariantList suggestions() const { return m_suggestions; }
    [[nodiscard]] int exactCount() const;
    [[nodiscard]] QVariantList roundUps() const { return m_roundUps; }
    [[nodiscard]] int roundUpPairCount() const { return static_cast<int>(m_roundUpPairs.size()); }
    [[nodiscard]] QVariantList transfers() const { return m_transfers; }
    [[nodiscard]] QString statusText() const { return m_status.text(); }
    [[nodiscard]] QString statusLevel() const { return m_status.variant(); }

    Q_INVOKABLE void refresh();
    // Index into suggestions().
    Q_INVOKABLE bool confirm(int index);
    Q_INVOKABLE bool refuse(int index);
    // The suggestions with the same amount on both sides. The user confirms the
    // others one by one.
    Q_INVOKABLE int confirmAll();
    Q_INVOKABLE bool linkRoundUps();
    // The found round-ups of an account become internal transfers.
    Q_INVOKABLE bool markRoundUps(int accountId);
    Q_INVOKABLE void begin();
    // True when there is a pair to propose.
    Q_INVOKABLE bool propose();
    // The credit of a transfer with one side only becomes the starting balance
    // of its account (Data::kStartingBalance).
    Q_INVOKABLE bool markStartingBalance(int transferId);
    // The rows of a confirmed transfer are not a transfer any more.
    Q_INVOKABLE bool cancelTransfer(int transferId);

signals:
    void changed();
    void statusChanged();

private:
    // Fewer debits than this can be a coincidence: they are not shown as found.
    static constexpr int kMinFoundRoundUps = 5;
    void computeRoundUps(const QVector<Data::Transaction>& rows, const QVector<Data::Account>& accounts);
    bool confirmPair(const TransferMatcher::Pair& pair);

    // propose(): only the pairs with a transaction or an asset operation after
    // these ids. -1: every pair.
    int m_lastTransactionId = -1;
    int m_lastOperationId = -1;
    QVector<TransferMatcher::Pair> m_pairs; // the same order as m_suggestions
    QVector<std::pair<int, int>> m_roundUpPairs; // the ids of the debit and of the credit
    QHash<int, QVector<int>> m_foundRoundUps;    // the account → the ids of its found round-ups
    QVariantList m_roundUps;
    QVariantList m_suggestions;
    QVariantList m_transfers;
    StatusMessage m_status;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_DATAENTRY_TRANSFERSCONTROLLER_H
