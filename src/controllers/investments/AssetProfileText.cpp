#include "AssetProfileText.h"

QString AssetProfileText::region(const QString& key)
{
    if (key.isEmpty()) {
        return tr("Not set");
    }
    if (key == QLatin1String("france")) {
        return tr("France");
    }
    if (key == QLatin1String("europe")) {
        return tr("Europe outside France");
    }
    if (key == QLatin1String("united_states")) {
        return tr("United States");
    }
    if (key == QLatin1String("asia")) {
        return tr("Asia-Pacific");
    }
    if (key == QLatin1String("emerging")) {
        return tr("Emerging markets");
    }
    if (key == QLatin1String("world")) {
        return tr("World");
    }
    if (key == QLatin1String("other")) {
        return tr("Other region");
    }
    if (key == QLatin1String("none")) {
        return tr("No country");
    }
    return key;
}

QString AssetProfileText::sector(const QString& key)
{
    if (key.isEmpty()) {
        return tr("Not set");
    }
    if (key == QLatin1String("diversified")) {
        return tr("Diversified");
    }
    if (key == QLatin1String("technology")) {
        return tr("Technology");
    }
    if (key == QLatin1String("financial")) {
        return tr("Finance");
    }
    if (key == QLatin1String("healthcare")) {
        return tr("Health");
    }
    if (key == QLatin1String("consumer_cyclical")) {
        return tr("Consumer, cyclical");
    }
    if (key == QLatin1String("consumer_defensive")) {
        return tr("Consumer, everyday");
    }
    if (key == QLatin1String("industrials")) {
        return tr("Industry");
    }
    if (key == QLatin1String("energy")) {
        return tr("Energy");
    }
    if (key == QLatin1String("utilities")) {
        return tr("Utilities");
    }
    if (key == QLatin1String("communication")) {
        return tr("Telecoms and media");
    }
    if (key == QLatin1String("materials")) {
        return tr("Materials");
    }
    if (key == QLatin1String("real_estate")) {
        return tr("Real estate");
    }
    if (key == QLatin1String("none")) {
        return tr("No sector");
    }
    return key;
}

QString AssetProfileText::currency(const QString& key)
{
    if (key.isEmpty()) {
        return tr("Not set");
    }
    if (key == QLatin1String("EUR")) {
        return tr("Euro");
    }
    if (key == QLatin1String("USD")) {
        return tr("Dollar");
    }
    if (key == QLatin1String("CHF")) {
        return tr("Swiss franc");
    }
    if (key == QLatin1String("GBP")) {
        return tr("Pound sterling");
    }
    if (key == QLatin1String("JPY")) {
        return tr("Yen");
    }
    if (key == QLatin1String("SEK")) {
        return tr("Swedish krona");
    }
    if (key == QLatin1String("NOK")) {
        return tr("Norwegian krone");
    }
    if (key == QLatin1String("DKK")) {
        return tr("Danish krone");
    }
    if (key == QLatin1String("CAD")) {
        return tr("Canadian dollar");
    }
    if (key == QLatin1String("AUD")) {
        return tr("Australian dollar");
    }
    if (key == QLatin1String("HKD")) {
        return tr("Hong Kong dollar");
    }
    if (key == QLatin1String("several")) {
        return tr("Several currencies");
    }
    if (key == QLatin1String("none")) {
        return tr("No currency");
    }
    return key;
}
