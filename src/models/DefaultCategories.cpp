#include "models/DefaultCategories.h"

#include <QCoreApplication>

#include <algorithm>
#include <array>
#include <cmath>

namespace Data {

namespace {

constexpr int kShadeStep = 11; // HSL lightness step between two shades (0-255)
// The lightness range of a shade (0-255): readable on the dark background,
// and not white.
constexpr double kMinLightness = 95.0;
constexpr double kMaxLightness = 215.0;

struct SeedSubcategory {
    const char* name;
    bool internalTransfer = false;
};

struct Seed {
    const char* name;
    const char* color;
    std::initializer_list<SeedSubcategory> subcategories;
};

// QT_TRANSLATE_NOOP marks the names for lupdate; they are translated in
// defaultCategories().
const std::array<Seed, 13> kSeed = {{
    { QT_TRANSLATE_NOOP("DefaultCategories", "Income"), "#a6e3a1", {
        { QT_TRANSLATE_NOOP("DefaultCategories", "Salary and bonuses") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Freelance") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Social benefits") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Refunds") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Interest and dividends") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Other income") },
    } },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Housing"), "#b4befe", {
        { QT_TRANSLATE_NOOP("DefaultCategories", "Rent") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Mortgage") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Charges") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Home insurance") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Furniture and repairs") },
    } },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Utilities"), "#f9e2af", {
        { QT_TRANSLATE_NOOP("DefaultCategories", "Electricity") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Gas") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Water") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Internet") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Mobile phone") },
    } },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Shopping"), "#fab387", {
        { QT_TRANSLATE_NOOP("DefaultCategories", "Supermarket") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Clothes and beauty") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Home and electronics") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Other shopping") },
    } },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Subscriptions"), "#f5c2e7", {
        { QT_TRANSLATE_NOOP("DefaultCategories", "Streaming and music") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Software and cloud") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Sport") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Other subscription") },
    } },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Transport"), "#89dceb", {
        { QT_TRANSLATE_NOOP("DefaultCategories", "Fuel") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Vehicle costs") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Public transit") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Train, plane and rideshare") },
    } },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Health"), "#f38ba8", {
        { QT_TRANSLATE_NOOP("DefaultCategories", "Care") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Health insurance") },
    } },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Leisure"), "#cba6f7", {
        { QT_TRANSLATE_NOOP("DefaultCategories", "Restaurants and bars") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Outings and hobbies") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Holidays") },
    } },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Children and education"), "#eba0ac", {
        { QT_TRANSLATE_NOOP("DefaultCategories", "Childcare") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "School and activities") },
    } },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Savings and investments"), "#74c7ec", {
        { QT_TRANSLATE_NOOP("DefaultCategories", "Savings"), true },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Investments"), true },
    } },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Taxes and fees"), "#f2cdcd", {
        { QT_TRANSLATE_NOOP("DefaultCategories", "Taxes") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Bank fees and fines") },
    } },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Gifts and donations"), "#f5e0dc", {} },
    { QT_TRANSLATE_NOOP("DefaultCategories", "Other"), "#6c7086", {
        { QT_TRANSLATE_NOOP("DefaultCategories", "Transfer to a person") },
        { QT_TRANSLATE_NOOP("DefaultCategories", "Cash withdrawal") },
    } },
}};

QString tr(const char* text)
{
    return QCoreApplication::translate("DefaultCategories", text);
}

bool isName(const QString& name, const char* source)
{
    return name == QLatin1String(source) || name == tr(source);
}

const Seed* seedOf(const QString& category)
{
    const auto seed = std::find_if(kSeed.cbegin(), kSeed.cend(),
                                          [&category](const Seed& s) { return isName(category, s.name); });
    return seed == kSeed.cend() ? nullptr : &*seed;
}

} // namespace

QString localizedCategory(const QString& category)
{
    const Seed* const seed = seedOf(category);
    return seed == nullptr ? category : tr(seed->name);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) — the parent, then the child
QString localizedSubcategory(const QString& category, const QString& subcategory)
{
    if (const Seed* const seed = seedOf(category)) {
        for (const SeedSubcategory& sub : seed->subcategories) {
            if (isName(subcategory, sub.name)) {
                return tr(sub.name);
            }
        }
    }
    return subcategory;
}

// Plain arithmetic: the core sources do not link Qt Gui (QColor).
QString categoryShade(const QString& color, int index)
{
    if (index == 0 || color.size() != 7) {
        return color;
    }
    bool ok = false;
    const uint rgb = color.mid(1).toUInt(&ok, 16);
    if (!ok) {
        return color;
    }
    const double r = ((rgb >> 16) & 0xff) / 255.0;
    const double g = ((rgb >> 8) & 0xff) / 255.0;
    const double b = (rgb & 0xff) / 255.0;
    const double maxC = std::max({r, g, b});
    const double minC = std::min({r, g, b});
    double h = 0.0;
    double sat = 0.0;
    const double l = (maxC + minC) / 2.0;
    const double d = maxC - minC;
    if (d > 0.0) {
        sat = l > 0.5 ? d / (2.0 - maxC - minC) : d / (maxC + minC);
        if (maxC == r) {
            h = (g - b) / d + (g < b ? 6.0 : 0.0);
        } else if (maxC == g) {
            h = (b - r) / d + 2.0;
        } else {
            h = (r - g) / d + 4.0;
        }
        h /= 6.0;
    }
    // The offsets -1, +1, -2, +2… steps, without the ones that leave the
    // range [kMinLightness, kMaxLightness]: a light colour gets more dark
    // shades, and no two shades are the same.
    const double base = l * 255.0;
    double newL = l;
    int found = 0;
    for (int k = 1; k <= 2 * 255 / kShadeStep && found < index; ++k) {
        const double candidate = base + ((k % 2 == 1) ? -1 : 1) * ((k + 1) / 2) * kShadeStep;
        if (candidate >= kMinLightness && candidate <= kMaxLightness) {
            ++found;
            newL = candidate / 255.0;
        }
    }

    const auto hueToRgb = [](double p, double q, double t) {
        if (t < 0.0) { t += 1.0; }
        if (t > 1.0) { t -= 1.0; }
        if (t < 1.0 / 6.0) { return p + (q - p) * 6.0 * t; }
        if (t < 1.0 / 2.0) { return q; }
        if (t < 2.0 / 3.0) { return p + (q - p) * (2.0 / 3.0 - t) * 6.0; }
        return p;
    };
    double nr = newL;
    double ng = newL;
    double nb = newL;
    if (sat > 0.0) {
        const double q = newL < 0.5 ? newL * (1.0 + sat) : newL + sat - newL * sat;
        const double p = 2.0 * newL - q;
        nr = hueToRgb(p, q, h + 1.0 / 3.0);
        ng = hueToRgb(p, q, h);
        nb = hueToRgb(p, q, h - 1.0 / 3.0);
    }
    const auto byte = [](double v) { return static_cast<uint>(std::lround(std::clamp(v, 0.0, 1.0) * 255.0)); };
    return QStringLiteral("#%1").arg((byte(nr) << 16) | (byte(ng) << 8) | byte(nb), 6, 16, QLatin1Char('0'));
}

QVector<DefaultCategory> defaultCategories()
{
    QVector<DefaultCategory> result;
    result.reserve(static_cast<qsizetype>(kSeed.size()));
    for (const Seed& seed : kSeed) {
        DefaultCategory category{tr(seed.name), QString::fromLatin1(seed.color), {}};
        int index = 0;
        for (const SeedSubcategory& sub : seed.subcategories) {
            category.subcategories.append(DefaultSubcategory{tr(sub.name), categoryShade(category.color, index++), sub.internalTransfer});
        }
        result.append(category);
    }
    return result;
}

} // namespace Data
