#ifndef FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ASSETPROFILECONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ASSETPROFILECONTROLLER_H

#include "market/MarketTypes.h"
#include "models/AssetProfile.h"

#include <QAbstractListModel>
#include <QHash>
#include <QString>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqml.h>

#include <cstdint>

// ── AssetProfileController ────────────────────────────────────────────────────
//
// The form that classifies the lines (qml/components/AssetProfileDialog.qml):
// the region, the sector and the risk currency of each asset held, or of one
// asset. For a linked asset with an empty value, it proposes what the market
// data source gives: the region of the market of a stock, its sector and the
// currency of its price, and "none" for a metal or a cryptocurrency. The
// source does not say what an ETF or a fund holds, so the proposal comes from
// its name (calc/FundProfile). The name that the user wrote counts too, also
// for an asset with no link. Nothing is written before save().
//
// A model, not a list of maps: a proposal that arrives changes one row, and a
// list that is open stays open.
class AssetProfileController : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT

    // [{ value, label }] for the three lists, with "Not set" (value "") first.
    Q_PROPERTY(QVariantList regionOptions READ regionOptions CONSTANT)
    Q_PROPERTY(QVariantList sectorOptions READ sectorOptions CONSTANT)
    Q_PROPERTY(QVariantList currencyOptions READ currencyOptions CONSTANT)
    Q_PROPERTY(int count READ count NOTIFY changed)
    // The proposals are being read.
    Q_PROPERTY(bool running READ running NOTIFY changed)
    // Some proposals could not be read (no connection).
    Q_PROPERTY(bool failed READ failed NOTIFY changed)
    // The values that are proposals, and the ones still to choose.
    Q_PROPERTY(int proposedCount READ proposedCount NOTIFY changed)
    Q_PROPERTY(int missingCount READ missingCount NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    enum Role : std::uint16_t {
        NameRole = Qt::UserRole + 1,
        DetailRole, // the account and the category
        RegionRole,
        SectorRole,
        CurrencyRole,
        RegionProposedRole,
        SectorProposedRole,
        CurrencyProposedRole,
    };
    enum Field : std::uint8_t { Region, Sector, Currency };
    Q_ENUM(Field)

    explicit AssetProfileController(QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] QVariantList regionOptions() const;
    [[nodiscard]] QVariantList sectorOptions() const;
    [[nodiscard]] QVariantList currencyOptions() const;
    [[nodiscard]] int count() const { return static_cast<int>(m_rows.size()); }
    [[nodiscard]] bool running() const { return !m_requests.isEmpty(); }
    [[nodiscard]] bool failed() const { return m_failed; }
    [[nodiscard]] int proposedCount() const;
    [[nodiscard]] int missingCount() const;
    [[nodiscard]] QString error() const { return m_error; }

    // Reads the asset `assetId`, or every asset held of the investment accounts
    // (-1), largest first, then asks for the proposals.
    Q_INVOKABLE void load(int assetId = -1);
    // The choice of the user.
    Q_INVOKABLE void setValue(int row, AssetProfileController::Field field, const QString& value);
    // Writes the rows that changed, the proposals too.
    Q_INVOKABLE bool save();

signals:
    void changed();

private:
    static constexpr int kFields = 3;
    struct Row {
        int assetId = -1;
        QString name;
        QString detail;
        QString category;
        QString symbol;
        QString officialName; // the name on the source, empty with no link
        QString priceCurrency;
        Data::AssetProfile saved;
        Data::AssetProfile profile;
        bool proposed[kFields] = {false, false, false};
        bool touched[kFields] = {false, false, false}; // chosen by the user
    };

    void requestProposals();
    void onQuotes(int requestId, const QVector<Market::Quote>& quotes, int total, const QString& error);
    // Fills the empty values of the rows of `symbol`, from the answer of the source.
    void propose(const QString& symbol, const Market::Quote& quote);
    // Fills them from the names, when the source says nothing about the asset.
    void proposeFromNames(const QString& symbol);
    void fill(int rowIndex, const Data::AssetProfile& proposal);
    [[nodiscard]] static QString& valueOf(Data::AssetProfile& profile, int field);

    QVector<Row> m_rows;
    QHash<int, QString> m_requests; // request id → symbol
    bool m_failed = false;
    QString m_error;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ASSETPROFILECONTROLLER_H
