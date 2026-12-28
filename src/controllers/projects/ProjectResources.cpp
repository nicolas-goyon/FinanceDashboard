#include "ProjectResources.h"

#include "calc/ProjectSheet.h"

#include <QCoreApplication>
#include <QDate>
#include <QLocale>
#include <QRegularExpression>
#include <QStringList>
#include <QVariantMap>
#include <QVector>

namespace {

struct Link {
    const char* title;
    const char* source; // a name, not translated
    const char* text;
    const char* url;
};
struct Topic {
    const char* title;
    QVector<Link> links;
};
struct Subject {
    const char* id;
    const char* title;
    QVector<Topic> topics;
};

// The last check of the links.
constexpr int kCheckedYear = 2026;
constexpr int kCheckedMonth = 12;

QString text(const char* source)
{
    return QCoreApplication::translate("ProjectResources", source);
}

const QVector<Subject>& all()
{
    static const QVector<Subject> subjects = {
        {"realEstate", QT_TRANSLATE_NOOP("ProjectResources", "Real estate"), {
            {QT_TRANSLATE_NOOP("ProjectResources", "Notary fees"), {
                {QT_TRANSLATE_NOOP("ProjectResources", "Calculate the notary fees"), "ANIL",
                 QT_TRANSLATE_NOOP("ProjectResources", "A calculator from the national agency for housing information."),
                 "https://www.anil.org/outils/outils-de-calcul/frais-dacquisition-dits-frais-de-notaire/"},
                {QT_TRANSLATE_NOOP("ProjectResources", "What the notary fees contain"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "The part of the notary, with its scale by price band, and the taxes."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F17701"},
                {QT_TRANSLATE_NOOP("ProjectResources", "The tax rate of each department"), "Impôts (DGFiP)",
                 QT_TRANSLATE_NOOP("ProjectResources", "The transfer tax is a part of the notary fees, and each department chooses its rate. Open the newest table (PDF)."),
                 "https://www.impots.gouv.fr/droits-denregistrement"},
                {QT_TRANSLATE_NOOP("ProjectResources", "How this rate can change"), "Collectivités locales (DGCL)",
                 QT_TRANSLATE_NOOP("ProjectResources", "The limits that the law sets to the departments, and until when."),
                 "https://www.collectivites-locales.gouv.fr/gerer-les-finances-publiques-locales/fiscalite-locale/fiscalite-indirecte-locale/droits-de-mutation"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Who raised the rate in 2025"), "Localtis (Banque des Territoires)",
                 QT_TRANSLATE_NOOP("ProjectResources", "An article of May 2025: the departments that raised it, and those that did not."),
                 "https://localtis.banquedesterritoires.fr/bibliotheque-des-actualites/trois-departements-sur-quatre-ont-augmente-le-taux-des-droits-de-mutation"},
                {QT_TRANSLATE_NOOP("ProjectResources", "The transfer tax from 2012 to 2023"), "Collectivités locales (DGCL)",
                 QT_TRANSLATE_NOOP("ProjectResources", "What the departments collected each year, why it changed, and the differences between them (PDF)."),
                 "https://collectivites-locales.gouv.fr/files/Accueil/DESL/2024/BIS_190_DMTO.pdf"},
            }},
            {QT_TRANSLATE_NOOP("ProjectResources", "Costs that you can forget"), {
                {QT_TRANSLATE_NOOP("ProjectResources", "The other costs of a purchase"), "ANIL",
                 QT_TRANSLATE_NOOP("ProjectResources", "Agency, guarantee of the loan, connections, taxes, insurance, moving: a list to compare with your lines."),
                 "https://www.anil.org/votre-besoin/acheter/financement/frais-annexes/"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Buy a flat in a shared building"), "ANIL",
                 QT_TRANSLATE_NOOP("ProjectResources", "The charges, the documents to ask for before you sign, and who pays the works."),
                 "https://www.anil.org/votre-besoin/gerer-un-bien/copropriete/devenir-proprietaire-achat-dun-logement-en-copropriete/"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Property tax"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "Who pays it, and who can pay less."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F59"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Local tax rates on a map"), "Impôts (DGFiP)",
                 QT_TRANSLATE_NOOP("ProjectResources", "The property tax rate of each town, to compare two places."),
                 "https://www.impots.gouv.fr/outil-de-visualisation-des-donnees-de-la-fiscalite-locale-des-particuliers-et-des-professionnels"},
            }},
            {QT_TRANSLATE_NOOP("ProjectResources", "Prices, rents and place"), {
                {QT_TRANSLATE_NOOP("ProjectResources", "Prices of the sales near an address"), "data.gouv.fr",
                 QT_TRANSLATE_NOOP("ProjectResources", "The real sales that the tax office recorded, and the change of the price per m²."),
                 "https://explore.data.gouv.fr/immobilier"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Price index of the old properties"), "Insee",
                 QT_TRANSLATE_NOOP("ProjectResources", "The change of the prices over the years, for the line \"Change of the prices a year\"."),
                 "https://www.insee.fr/fr/statistiques/serie/010567059"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Rents of each town"), "ANIL, data.gouv.fr",
                 QT_TRANSLATE_NOOP("ProjectResources", "Estimated rents per m² in 2025, with charges, to compare buying with renting."),
                 "https://www.data.gouv.fr/datasets/carte-des-loyers-indicateurs-de-loyers-dannonce-par-commune-en-2025"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Risks of an address"), "Géorisques",
                 QT_TRANSLATE_NOOP("ProjectResources", "Floods, clay soils, pollution: check the address before you make an offer."),
                 "https://www.georisques.gouv.fr/"},
            }},
            {QT_TRANSLATE_NOOP("ProjectResources", "Home loan"), {
                {QT_TRANSLATE_NOOP("ProjectResources", "Rates of the new home loans"), "Banque de France",
                 QT_TRANSLATE_NOOP("ProjectResources", "The average rate month after month, to check the rate of your loan."),
                 "https://webstat.banque-france.fr/fr/selection/1301/"},
                {QT_TRANSLATE_NOOP("ProjectResources", "How much you can borrow"), "ANIL",
                 QT_TRANSLATE_NOOP("ProjectResources", "A calculator of your budget for the purchase."),
                 "https://www.anil.org/outils/outils-de-calcul/diagnostic-de-financement/"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Zero-interest loan (PTZ)"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "The conditions: your income, the place and the property."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F10871"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Insurance of the loan"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "You can choose another insurer than the bank."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F1671"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Early repayment"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "The maximum penalty when you sell before the end of the loan, and when there is none."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F1669"},
            }},
            {QT_TRANSLATE_NOOP("ProjectResources", "Works and resale"), {
                {QT_TRANSLATE_NOOP("ProjectResources", "Help to pay the works"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "The public aids for a renovation, with their calculators."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F31911"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Quote or contract for the works"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "What a company must give you before it starts."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F2533"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Tax on the gain of a sale"), "ANIL",
                 QT_TRANSLATE_NOOP("ProjectResources", "A calculator of the gain, and of the tax to pay if there is one."),
                 "https://www.anil.org/outils/outils-de-calcul/plus-value-immobiliere/"},
            }},
        }},
        {"car", QT_TRANSLATE_NOOP("ProjectResources", "Car"), {
            {QT_TRANSLATE_NOOP("ProjectResources", "Registration and taxes"), {
                {QT_TRANSLATE_NOOP("ProjectResources", "Calculate the price of the registration"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "The calculator uses the car and your department."),
                 "https://www.service-public.gouv.fr/simulateur/calcul/cout-certificat-immatriculation"},
                {QT_TRANSLATE_NOOP("ProjectResources", "What the registration contains"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "The taxes, one by one, and the part of the region."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F19211"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Tax on the CO2 of the car"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "Paid once, at the first registration in France. It can be several thousand euros."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F35947"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Tax on the weight of the car"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "It is added to the tax on the CO2 for a heavy car."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F35950"},
            }},
            {QT_TRANSLATE_NOOP("ProjectResources", "What the car costs each month"), {
                {QT_TRANSLATE_NOOP("ProjectResources", "The average budget of a car"), "Roole Data",
                 QT_TRANSLATE_NOOP("ProjectResources", "A study of 2025 by a private car club: purchase, insurance, parking, energy, maintenance and tolls (PDF)."),
                 "https://assets.prod.roole.fr/data/assets/CP_Etude_Budget_Automobile_2025_Roole_Data_e41c193beb.pdf"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Price of the insurance"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "What makes it go up or down."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F2599"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Fuel prices near you"), "Ministère de l'Économie",
                 QT_TRANSLATE_NOOP("ProjectResources", "The price of each station."),
                 "https://www.prix-carburants.gouv.fr/"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Prices of the technical inspection"), "DGCCRF",
                 QT_TRANSLATE_NOOP("ProjectResources", "Compare the centres on a map."),
                 "https://prix.conso.gouv.fr/controle-technique"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Choose an electric car"), "ADEME",
                 QT_TRANSLATE_NOOP("ProjectResources", "Charging, maintenance, insurance, loss of value and aids."),
                 "https://agirpourlatransition.ademe.fr/particuliers/mieux-consommer/mieux-choisir/bien-choisir-voiture-electrique"},
            }},
            {QT_TRANSLATE_NOOP("ProjectResources", "Buy a used car"), {
                {QT_TRANSLATE_NOOP("ProjectResources", "History of a used car"), "HistoVec",
                 QT_TRANSLATE_NOOP("ProjectResources", "Owners, accidents, mileage: ask the seller for this free report."),
                 "https://histovec.interieur.gouv.fr/histovec/accueil"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Rules of the technical inspection"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "When it is necessary, and what happens after a failure."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F2878"},
            }},
            {QT_TRANSLATE_NOOP("ProjectResources", "Pay for the car"), {
                {QT_TRANSLATE_NOOP("ProjectResources", "Loan for a purchase"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "A loan for one purchase, for example a car, and your rights."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F2434"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Lease with or without a purchase (LOA, LLD)"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "The difference between the two, to compare with a loan."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F2437"},
            }},
        }},
        {"other", QT_TRANSLATE_NOOP("ProjectResources", "Other projects"), {
            {QT_TRANSLATE_NOOP("ProjectResources", "Budget and loan"), {
                {QT_TRANSLATE_NOOP("ProjectResources", "Calculate your budget"), "Institut national de la consommation",
                 QT_TRANSLATE_NOOP("ProjectResources", "A sheet to download, with the expenses of 12 months."),
                 "https://www.inc-conso.fr/content/banque/calculez-votre-budget"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Tools for your money"), "Mes questions d'argent (Banque de France)",
                 QT_TRANSLATE_NOOP("ProjectResources", "Guides and tools about the budget, the savings and the loans."),
                 "https://www.mesquestionsdargent.fr/boite-outils"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Loan for a purchase"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "A loan for one purchase, for example a car, and your rights."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F2434"},
            }},
            {QT_TRANSLATE_NOOP("ProjectResources", "Works"), {
                {QT_TRANSLATE_NOOP("ProjectResources", "Help to pay the works"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "The public aids for a renovation, with their calculators."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F31911"},
                {QT_TRANSLATE_NOOP("ProjectResources", "Quote or contract for the works"), "Service Public",
                 QT_TRANSLATE_NOOP("ProjectResources", "What a company must give you before it starts."),
                 "https://www.service-public.gouv.fr/particuliers/vosdroits/F2533"},
            }},
            {QT_TRANSLATE_NOOP("ProjectResources", "Trip"), {
                {QT_TRANSLATE_NOOP("ProjectResources", "Advice for travellers"), "France Diplomatie",
                 QT_TRANSLATE_NOOP("ProjectResources", "The safety and the entry rules of each country, before you book."),
                 "https://www.diplomatie.gouv.fr/fr/conseils-aux-voyageurs/"},
            }},
        }},
    };
    return subjects;
}

QVariantMap linkMap(const Link& link)
{
    const QString url = QString::fromUtf8(link.url);
    QString host = QUrl(url).host();
    if (host.startsWith(QStringLiteral("www."))) {
        host.remove(0, 4);
    }
    return {{"title", text(link.title)}, {"source", QString::fromUtf8(link.source)}, {"host", host},
            {"text", text(link.text)}, {"url", url}};
}

} // namespace

namespace ProjectResources {

QVariantList subjects()
{
    QVariantList result;
    for (const Subject& subject : all()) {
        QVariantList topics;
        for (const Topic& topic : subject.topics) {
            QVariantList links;
            for (const Link& link : topic.links) {
                links.append(linkMap(link));
            }
            topics.append(QVariantMap{{"title", text(topic.title)}, {"links", links}});
        }
        result.append(QVariantMap{{"id", QString::fromUtf8(subject.id)}, {"title", text(subject.title)}, {"topics", topics}});
    }
    return result;
}

QString subjectOf(const Data::Project& project)
{
    QStringList names{project.name};
    for (const Data::ProjectEvent& event : project.events) {
        names.append(event.name);
    }
    for (const Data::ProjectLine& line : project.lines) {
        names.append(line.name);
    }
    const QString text = ProjectSheet::normalized(names.join(QLatin1Char(' ')));
    // The words are in the two languages of the app, with no accent.
    static const QRegularExpression home(QStringLiteral("\\b(?:house|home|flat|apartment|land|notary|maison|appartements?|appart|studio|terrain|"
                                                        "immobilier|notaire)\\b"));
    static const QRegularExpression car(QStringLiteral("\\b(?:car|motorbike|voiture|auto|moto|carte grise)\\b"));
    if (home.match(text).hasMatch()) {
        return QStringLiteral("realEstate");
    }
    return car.match(text).hasMatch() ? QStringLiteral("car") : QStringLiteral("other");
}

QString checkedOn()
{
    return QLocale().toString(QDate(kCheckedYear, kCheckedMonth, 1), QStringLiteral("MMMM yyyy"));
}

bool contains(const QUrl& url)
{
    for (const Subject& subject : all()) {
        for (const Topic& topic : subject.topics) {
            for (const Link& link : topic.links) {
                if (url == QUrl(QString::fromUtf8(link.url))) {
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace ProjectResources
