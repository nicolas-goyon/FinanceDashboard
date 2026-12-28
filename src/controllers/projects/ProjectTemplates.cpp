#include "ProjectTemplates.h"

#include "calc/ProjectScript.h"

#include <QCoreApplication>
#include <QLocale>

namespace {

QString text(const char* source)
{
    return QCoreApplication::translate("ProjectTemplates", source);
}

struct Script {
    const char* english;
    const char* french;
};

constexpr Script kGeneric = {
    R"(project "My project"

purchase "My project" in 12 months
  first cost = 1 000
  unexpected costs = 10 % * [first cost]
)",
    R"(projet "Mon projet"

achat "Mon projet" dans 12 mois
  premier coût = 1 000
  imprévus = 10 % * [premier coût]
)"};

constexpr Script kCar = {
    R"(project "New car"

assumptions
  time kept = 60 months
  loss of value a year = 15 %

purchase "Car" in 9 months
  price = 21 000
  registration = 320
  equipment = 400
funding
  trade-in of the old car = 2 500
loan "Car loan"
  rate = 5 %
  duration = 48 months
  maximum payment = 350
every month
  insurance and maintenance = 130

results
  value at the resale = GROWTH([Car.price]; -[loss of value a year]; [time kept])
  real cost a month = ([Car.total] + [Car loan.cost] - [value at the resale]) / [time kept] + [insurance and maintenance]
)",
    R"(projet "Nouvelle voiture"

hypothèses
  temps gardé = 60 mois
  perte de valeur par an = 15 %

achat "Voiture" dans 9 mois
  prix = 21 000
  carte grise = 320
  équipement = 400
aides
  reprise de l'ancienne voiture = 2 500
prêt "Prêt auto"
  taux = 5 %
  durée = 48 mois
  mensualité max = 350
chaque mois
  assurance et entretien = 130

résultats
  valeur à la revente = CROISSANCE([Voiture.prix]; -[perte de valeur par an]; [temps gardé])
  coût réel par mois = ([Voiture.total] + [Prêt auto.coût] - [valeur à la revente]) / [temps gardé] + [assurance et entretien]
)"};

constexpr Script kHouse = {
    R"(project "House purchase"

purchase "House" in 36 months
  price = 250 000
  notary fees = 8 % * [price]
  works = 15 000
  moving = 1 500
  furniture = 3 000
loan "Home loan"
  rate = 3,9 %
  insurance = 0,30 %
  duration = 20 years
  fees = 1,2 %
  maximum payment = 35 % * [#Monthly income]
every month
  maintenance and charges = 150
every year
  property tax = 1 400

results
  budget of the house a month = [Home loan.payment] + [property tax] / 12 + [maintenance and charges]
  part of the loan in my income (%) = IF([#Monthly income] > 0; [Home loan.payment] / [#Monthly income]; 0)
)",
    R"(projet "Achat de la maison"

achat "Maison" dans 36 mois
  prix = 250 000
  frais de notaire = 8 % * [prix]
  travaux = 15 000
  déménagement = 1 500
  meubles = 3 000
prêt "Prêt maison"
  taux = 3,9 %
  assurance = 0,30 %
  durée = 20 ans
  frais = 1,2 %
  mensualité max = 35 % * [#Revenus mensuels]
chaque mois
  entretien et charges = 150
chaque année
  taxe foncière = 1 400

résultats
  budget de la maison par mois = [Prêt maison.mensualité] + [taxe foncière] / 12 + [entretien et charges]
  part du prêt dans mes revenus (%) = SI([#Revenus mensuels] > 0; [Prêt maison.mensualité] / [#Revenus mensuels]; 0)
)"};

constexpr Script kHouseAndCar = {
    R"(project "House and car"

purchase "Car" in 6 months
  price = 14 000
  registration = 250
every month
  insurance and maintenance = 110

purchase "House" after "Car" 24 months
  price = 235 000
  notary fees = 8 % * [price]
  works = 10 000
  moving = 1 200
loan "Home loan"
  rate = 3,9 %
  insurance = 0,30 %
  duration = 25 years
  fees = 1,2 %
  maximum payment = 35 % * [#Monthly income]
every year
  property tax = 1 300
)",
    R"(projet "Maison et voiture"

achat "Voiture" dans 6 mois
  prix = 14 000
  carte grise = 250
chaque mois
  assurance et entretien = 110

achat "Maison" après "Voiture" 24 mois
  prix = 235 000
  frais de notaire = 8 % * [prix]
  travaux = 10 000
  déménagement = 1 200
prêt "Prêt maison"
  taux = 3,9 %
  assurance = 0,30 %
  durée = 25 ans
  frais = 1,2 %
  mensualité max = 35 % * [#Revenus mensuels]
chaque année
  taxe foncière = 1 300
)"};

constexpr Script kTwoFlats = {
    R"(project "Two flats"

assumptions
  time kept = 24 months
  change of the prices a year = 0 %

purchase "Flat 1" in 9 months
  price = 220 000
  notary fees = 8 % * [price]
  works = 4 000
  moving = 900
loan "Loan 1"
  rate = 3,9 %
  insurance = 0,30 %
  duration = 25 years
  fees = 1,2 %
  maximum payment = 35 % * [#Monthly income]
every month
  owner charges = 60
every year
  property tax = 1 000

sale "Flat 1" after [time kept]
  sale price = GROWTH([Flat 1.price]; [change of the prices a year]; [time kept])
  agency = 5 % * [sale price]
  early repayment penalty = MIN(3 % * [Loan 1.left to pay]; [Loan 1.left to pay] * [Loan 1.rate] / 2)

purchase "Flat 2" after "Flat 1" [time kept]
  price = [sale Flat 1.sale price]
  notary fees = 8 % * [price]
  moving = 900
loan "Loan 2"
  rate = 3,9 %
  insurance = 0,30 %
  duration = 25 years
  fees = 1,2 %
  maximum payment = 35 % * [#Monthly income]

compare "Rent"
  rent = 950

outlook
  duration = 10 years
  savings a month = 500
  return = 2 %
  change of the prices = [change of the prices a year]
situation "Buy, sell, buy again"
  purchases = all
situation "Buy later"
  purchases = Flat 2
situation "Stay a tenant"
  purchases = none
)",
    R"(projet "Deux appartements"

hypothèses
  temps gardé = 24 mois
  évolution des prix par an = 0 %

achat "Appartement 1" dans 9 mois
  prix = 220 000
  frais de notaire = 8 % * [prix]
  travaux = 4 000
  déménagement = 900
prêt "Prêt 1"
  taux = 3,9 %
  assurance = 0,30 %
  durée = 25 ans
  frais = 1,2 %
  mensualité max = 35 % * [#Revenus mensuels]
chaque mois
  charges de propriétaire = 60
chaque année
  taxe foncière = 1 000

vente "Appartement 1" après [temps gardé]
  prix de vente = CROISSANCE([Appartement 1.prix]; [évolution des prix par an]; [temps gardé])
  agence = 5 % * [prix de vente]
  pénalité de remboursement = MIN(3 % * [Prêt 1.reste dû]; [Prêt 1.reste dû] * [Prêt 1.taux] / 2)

achat "Appartement 2" après "Appartement 1" [temps gardé]
  prix = [vente Appartement 1.prix de vente]
  frais de notaire = 8 % * [prix]
  déménagement = 900
prêt "Prêt 2"
  taux = 3,9 %
  assurance = 0,30 %
  durée = 25 ans
  frais = 1,2 %
  mensualité max = 35 % * [#Revenus mensuels]

comparer "Louer"
  loyer = 950

bilan
  durée = 10 ans
  épargne par mois = 500
  rendement = 2 %
  évolution des prix = [évolution des prix par an]
situation "Acheter, revendre, racheter"
  achats = tous
situation "Acheter plus tard"
  achats = Appartement 2
situation "Rester en location"
  achats = aucun
)"};

const Script& scriptOf(ProjectTemplates::Kind kind)
{
    using ProjectTemplates::Kind;
    switch (kind) {
    case Kind::Car: return kCar;
    case Kind::House: return kHouse;
    case Kind::HouseAndCar: return kHouseAndCar;
    case Kind::TwoFlats: return kTwoFlats;
    case Kind::Generic: break;
    }
    return kGeneric;
}

} // namespace

namespace ProjectTemplates {

QString script(Kind kind)
{
    const Script& source = scriptOf(kind);
    return QString::fromUtf8(QLocale().language() == QLocale::French ? source.french : source.english);
}

Data::Project make(Kind kind, const QDate& today)
{
    Data::Project project = ProjectScript::make(script(kind));
    ProjectScript::fixDates(project, today);
    return project;
}

QString title(Kind kind)
{
    switch (kind) {
    case Kind::Car: return text(QT_TRANSLATE_NOOP("ProjectTemplates", "A car"));
    case Kind::House: return text(QT_TRANSLATE_NOOP("ProjectTemplates", "A house"));
    case Kind::HouseAndCar: return text(QT_TRANSLATE_NOOP("ProjectTemplates", "A house and a car"));
    case Kind::TwoFlats: return text(QT_TRANSLATE_NOOP("ProjectTemplates", "Two flats, one after the other"));
    case Kind::Generic: break;
    }
    return text(QT_TRANSLATE_NOOP("ProjectTemplates", "Another project"));
}

QString question(Kind kind)
{
    switch (kind) {
    case Kind::Car: return text(QT_TRANSLATE_NOOP("ProjectTemplates", "How much does it really cost a month?"));
    case Kind::House: return text(QT_TRANSLATE_NOOP("ProjectTemplates", "How much to borrow, and can you pay it each month?"));
    case Kind::HouseAndCar: return text(QT_TRANSLATE_NOOP("ProjectTemplates", "Does the car leave enough money for the house?"));
    case Kind::TwoFlats: return text(QT_TRANSLATE_NOOP("ProjectTemplates", "Buy, sell, and buy again two years later: is it more expensive than a rent?"));
    case Kind::Generic: break;
    }
    return text(QT_TRANSLATE_NOOP("ProjectTemplates", "A trip, works, a wedding: a sheet that is almost empty."));
}

QStringList contents(Kind kind)
{
    switch (kind) {
    case Kind::Car:
        return {text(QT_TRANSLATE_NOOP("ProjectTemplates", "Trade-in of the old one")),
                text(QT_TRANSLATE_NOOP("ProjectTemplates", "Short loan")),
                text(QT_TRANSLATE_NOOP("ProjectTemplates", "Resale and cost a month"))};
    case Kind::House:
        return {text(QT_TRANSLATE_NOOP("ProjectTemplates", "Notary as a rate of the price, works, moving")),
                text(QT_TRANSLATE_NOOP("ProjectTemplates", "Long loan with insurance and a maximum payment")),
                text(QT_TRANSLATE_NOOP("ProjectTemplates", "Budget a month once you live there"))};
    case Kind::HouseAndCar:
        return {text(QT_TRANSLATE_NOOP("ProjectTemplates", "Two purchases, two years apart")),
                text(QT_TRANSLATE_NOOP("ProjectTemplates", "What is left after the first one")),
                text(QT_TRANSLATE_NOOP("ProjectTemplates", "A loan for the house only"))};
    case Kind::TwoFlats:
        return {text(QT_TRANSLATE_NOOP("ProjectTemplates", "Two purchases, a sale and two loans")),
                text(QT_TRANSLATE_NOOP("ProjectTemplates", "Comparison with a rent, and what is left after 10 years")),
                text(QT_TRANSLATE_NOOP("ProjectTemplates", "What costs the most, and when buying is cheaper"))};
    case Kind::Generic: break;
    }
    return {text(QT_TRANSLATE_NOOP("ProjectTemplates", "An amount to reach")),
            text(QT_TRANSLATE_NOOP("ProjectTemplates", "As many purchases, lines and loans as you want"))};
}

} // namespace ProjectTemplates
