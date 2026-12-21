#ifndef FINANCEDASHBOARD_CONTROLLERS_MARKET_MARKETASSETCONTROLLER_H
#define FINANCEDASHBOARD_CONTROLLERS_MARKET_MARKETASSETCONTROLLER_H

#include "market/MarketTypes.h"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqml.h>

// ── MarketAssetController ─────────────────────────────────────────────────────
//
// Backs qml/pages/MarketAssetView.qml: one asset of the market explorer. Its
// price history for a range (1 month to "max"), as a price or as a change in
// % since the start of the range, the figures of the range (MarketStats) and
// the table of the prices. The QML sets `symbol` (and `name`, shown until the
// source answers); a change of `symbol` or of `range` reads the history.
class MarketAssetController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString symbol READ symbol WRITE setSymbol NOTIFY symbolChanged)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY changed)
    // "1mo", "3mo", "6mo", "1y", "5y", "max"
    Q_PROPERTY(QString range READ range WRITE setRange NOTIFY changed)
    // [{ key, label }]
    Q_PROPERTY(QVariantList ranges READ ranges CONSTANT)
    // True: the chart shows the change in % since the first point.
    Q_PROPERTY(bool showPercent READ showPercent WRITE setShowPercent NOTIFY changed)
    Q_PROPERTY(bool loading READ loading NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(bool hasData READ hasData NOTIFY changed)
    Q_PROPERTY(QString kindLabel READ kindLabel NOTIFY changed)
    Q_PROPERTY(QString exchange READ exchange NOTIFY changed)
    Q_PROPERTY(QString currency READ currency NOTIFY changed)
    Q_PROPERTY(QString priceText READ priceText NOTIFY changed)
    Q_PROPERTY(QString changeText READ changeText NOTIFY changed)
    Q_PROPERTY(int changeTone READ changeTone NOTIFY changed)
    // [{ label, value, sub, tone }]
    Q_PROPERTY(QVariantList stats READ stats NOTIFY changed)
    // Newest first: [{ dateText, closeText, changeText, tone }]
    Q_PROPERTY(QVariantList historyRows READ historyRows NOTIFY changed)
    // The axes of the chart.
    Q_PROPERTY(double minTimeMs READ minTimeMs NOTIFY changed)
    Q_PROPERTY(double maxTimeMs READ maxTimeMs NOTIFY changed)
    Q_PROPERTY(double minValue READ minValue NOTIFY changed)
    Q_PROPERTY(double maxValue READ maxValue NOTIFY changed)
    // The date format of the axis and of the tool tips for the range.
    Q_PROPERTY(QString axisDateFormat READ axisDateFormat NOTIFY changed)
    Q_PROPERTY(QString tipDateFormat READ tipDateFormat NOTIFY changed)
    Q_PROPERTY(bool watched READ watched NOTIFY changed)
    Q_PROPERTY(QString sourceName READ sourceName CONSTANT)

public:
    explicit MarketAssetController(QObject* parent = nullptr);

    [[nodiscard]] QString symbol() const { return m_symbol; }
    void setSymbol(const QString& symbol);
    [[nodiscard]] QString name() const { return m_name; }
    void setName(const QString& name);
    [[nodiscard]] QString range() const { return Market::rangeKey(m_range); }
    void setRange(const QString& key);
    [[nodiscard]] QVariantList ranges() const;
    [[nodiscard]] bool showPercent() const { return m_showPercent; }
    void setShowPercent(bool value);
    [[nodiscard]] bool loading() const { return m_requestId != 0; }
    [[nodiscard]] QString error() const { return m_error; }
    [[nodiscard]] bool hasData() const { return !m_history.closes.isEmpty(); }
    [[nodiscard]] QString kindLabel() const;
    [[nodiscard]] QString exchange() const { return m_history.exchange; }
    [[nodiscard]] QString currency() const { return m_history.currency; }
    [[nodiscard]] QString priceText() const;
    [[nodiscard]] QString changeText() const;
    [[nodiscard]] int changeTone() const;
    [[nodiscard]] QVariantList stats() const { return m_stats; }
    [[nodiscard]] QVariantList historyRows() const { return m_historyRows; }
    [[nodiscard]] double minTimeMs() const { return m_minTimeMs; }
    [[nodiscard]] double maxTimeMs() const { return m_maxTimeMs; }
    [[nodiscard]] double minValue() const { return m_minValue; }
    [[nodiscard]] double maxValue() const { return m_maxValue; }
    [[nodiscard]] QString axisDateFormat() const;
    [[nodiscard]] QString tipDateFormat() const;
    [[nodiscard]] bool watched() const;
    [[nodiscard]] QString sourceName() const;

    // The points of the chart: the times (ms) and the prices, or the change
    // in % since the first point when showPercent.
    Q_INVOKABLE [[nodiscard]] QVariantList times() const;
    Q_INVOKABLE [[nodiscard]] QVariantList values() const;

    Q_INVOKABLE void reload();
    Q_INVOKABLE void toggleWatched();
    Q_INVOKABLE void openAssetPage() const;
    Q_INVOKABLE void openHistoryPage() const;

signals:
    void symbolChanged();
    void changed();

private:
    void onHistory(int requestId, const Market::History& history, const QString& error);
    void compute();

    QString m_symbol;
    QString m_name;
    Market::Range m_range = Market::Range::Year1;
    bool m_showPercent = false;
    int m_requestId = 0;
    QString m_error;
    Market::History m_history;
    QVariantList m_stats, m_historyRows;
    double m_minTimeMs = 0, m_maxTimeMs = 0, m_minValue = 0, m_maxValue = 1;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_MARKET_MARKETASSETCONTROLLER_H
