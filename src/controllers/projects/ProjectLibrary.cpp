#include "ProjectLibrary.h"

#include "ProjectText.h"
#include "calc/ProjectSheet.h"

#include <QLocale>
#include <QVariantMap>
#include <QVector>

#include <cstdint>

namespace {

enum class Type : std::uint8_t { Block, Moment, Text, Amount, Rate, Duration, Date, Number, Comment, Unit };

struct Both {
    const char* english;
    const char* french;
};
struct Entry {
    Both label;
    Type type;
    Both text;
    Both insert;
    bool alone;
};
struct Group {
    const char* id;
    Both title;
    QVector<Entry> entries;
};

QString shown(const Both& text)
{
    return QString::fromUtf8(QLocale().language() == QLocale::French ? text.french : text.english);
}

QString typeText(Type type)
{
    switch (type) {
    case Type::Block: return shown({"part", "partie"});
    case Type::Moment: return shown({"moment", "moment"});
    case Type::Text: return shown({"text", "texte"});
    case Type::Amount: return shown({"amount", "montant"});
    case Type::Rate: return shown({"rate", "taux"});
    case Type::Duration: return shown({"months", "mois"});
    case Type::Date: return shown({"date", "date"});
    case Type::Number: return shown({"number", "nombre"});
    case Type::Comment: return shown({"comment", "commentaire"});
    case Type::Unit: return shown({"unit", "unité"});
    }
    return {};
}

QString typeText(Data::ProjectUnit unit)
{
    switch (unit) {
    case Data::ProjectUnit::Money: return typeText(Type::Amount);
    case Data::ProjectUnit::Percent: return typeText(Type::Rate);
    case Data::ProjectUnit::Months: return typeText(Type::Duration);
    case Data::ProjectUnit::Number: break;
    }
    return typeText(Type::Number);
}

const QVector<Group>& groups()
{
    static const QVector<Group> all = {
        {"blocks", {"Parts of a project", "Les parties du projet"}, {
            {{"project", "projet"}, Type::Text,
             {"The name of the project, at the top.",
              "Le nom du projet, tout en haut."},
             {"project \"{Name}\"", "projet \"{Nom}\""}, true},
            {{"assumptions", "hypothèses"}, Type::Block,
             {"Values that you use again in the other lines: a rent, a rate, a price.",
              "Des valeurs à réutiliser dans les autres lignes : un loyer, un taux, un prix."},
             {"assumptions\n  {rent} = 700", "hypothèses\n  {loyer} = 700"}, true},
            {{"purchase", "achat"}, Type::Block,
             {"Something to buy, at a month or after a delay. The first line is the price. The next ones are the other costs.",
              "Une chose à acheter, à un mois donné ou après un délai. La première ligne est le prix, les suivantes sont les autres frais."},
             {"purchase \"{Name}\" in 12 months\n  price = 200 000", "achat \"{Nom}\" dans 12 mois\n  prix = 200 000"}, true},
            {{"purchase after another one", "achat après un autre"}, Type::Block,
             {"The same, some months after another purchase.",
              "La même chose, quelques mois après un autre achat."},
             {"purchase \"{Name}\" after \"Flat\" 24 months\n  price = 200 000", "achat \"{Nom}\" après \"T2\" 24 mois\n  prix = 200 000"}, true},
            {{"funding", "aides"}, Type::Block,
             {"Under a purchase: what pays for it with no loan and no savings, such as a gift for this purchase.",
              "Sous un achat : ce qui le paie sans prêt ni épargne, comme un don pour cet achat."},
             {"funding\n  {gift} = 10 000", "aides\n  {don} = 10 000"}, true},
            {{"loan", "prêt"}, Type::Block,
             {"Under a purchase. With no amount, it lends what the savings do not pay.",
              "Sous un achat. Sans montant, il prête ce que l'épargne ne paie pas."},
             {"loan \"{Loan}\"\n  rate = 3,8 %\n  duration = 20 years", "prêt \"{Prêt}\"\n  taux = 3,8 %\n  durée = 20 ans"}, true},
            {{"sale", "vente"}, Type::Block,
             {"Sells a purchase. The first line is the price, the others are costs. The rest of the loan is paid back.",
              "Revend un achat. La première ligne est le prix, les autres sont des frais. Le reste du prêt est remboursé."},
             {"sale \"{Flat}\" after 24 months\n  price = 200 000", "vente \"{T2}\" après 24 mois\n  prix = 200 000"}, true},
            {{"value", "valeur"}, Type::Block,
             {"Under a purchase: what it is worth in the outlook, if this is not its price. A line in % is its change a year.",
              "Sous un achat : ce qu'il vaut dans le bilan, si ce n'est pas son prix. Une ligne en % est son évolution par an."},
             {"value\n  home = {210 000}", "valeur\n  logement = {210 000}"}, true},
            {{"extra savings", "épargne en plus"}, Type::Block,
             {"Money that is on none of your accounts. With \"from purchase\", it comes on the day of the first purchase.",
              "De l'argent qui n'est sur aucun compte. Avec « dès achat », il arrive le jour du premier achat."},
             {"extra savings from purchase\n  {gift} = 20 000", "épargne en plus dès achat\n  {don} = 20 000"}, true},
            {{"timeline", "chronologie"}, Type::Block,
             {"The parts that start with \"every month\", \"once\"… under it count in each situation.",
              "Les parties « chaque mois », « une fois »… placées dessous comptent dans toutes les situations."},
             {"timeline\nevery month before purchase\n  {rent} = 700", "chronologie\nchaque mois avant achat\n  {loyer} = 700"}, true},
            {{"outlook", "bilan"}, Type::Block,
             {"What you have at a date: savings, value of the purchases, loans.",
              "Ce que vous avez à une date : épargne, valeur des biens, prêts."},
             {"outlook\n  until = December {2035}\n  budget a month = 1 700\n  return = 3 %", "bilan\n  jusqu'à = décembre {2035}\n  budget par mois = 1 700\n  rendement = 3 %"}, true},
            {{"situation", "situation"}, Type::Block,
             {"A line of the outlook: some of the purchases, or other values for the assumptions.",
              "Une ligne du bilan : une partie des achats, ou d'autres valeurs pour les hypothèses."},
             {"situation \"{Stay a tenant}\"\n  purchases = none", "situation \"{Rester locataire}\"\n  achats = aucun"}, true},
            {{"results", "résultats"}, Type::Block,
             {"Calculations that are in no total. The presentation shows them.",
              "Des calculs hors des totaux. La présentation les affiche."},
             {"results\n  {savings at the end} = [outlook.savings]", "résultats\n  {épargne à la fin} = [bilan.épargne]"}, true},
            {{"compare", "comparer"}, Type::Block,
             {"Another solution, each month, to compare with a purchase that you sell.",
              "Une autre solution, par mois, à comparer avec un achat que vous revendez."},
             {"compare \"{Rent}\"\n  rent = 700", "comparer \"{Louer}\"\n  loyer = 700"}, true},
        }},
        {"graphs", {"Graphs", "Graphiques"}, {
            {{"graph", "graphique"}, Type::Block,
             {"In the presentation: a curve for each line, month after month.",
              "Dans la présentation : une courbe par ligne, mois après mois."},
             {"graph \"{My savings}\"\n  savings = [outlook.savings]\n  goods = [outlook.goods]", "graphique \"{Mon épargne}\"\n  épargne = [bilan.épargne]\n  biens = [bilan.biens]"}, true},
            {{"bars", "barres"}, Type::Block,
             {"In the presentation: a bar for each line.",
              "Dans la présentation : une barre par ligne."},
             {"bars \"{At the end}\"\n  savings = [outlook.savings]\n  goods = [outlook.goods]", "barres \"{À la fin}\"\n  épargne = [bilan.épargne]\n  biens = [bilan.biens]"}, true},
        }},
        {"timeline", {"When: before, during, after", "Quand : avant, pendant, après"}, {
            {{"every month", "chaque mois"}, Type::Block,
             {"A cost of each month. Under a purchase, it starts after it.",
              "Une dépense de chaque mois. Sous un achat, elle commence après lui."},
             {"every month\n  {charges} = 100", "chaque mois\n  {charges} = 100"}, true},
            {{"every year", "chaque année"}, Type::Block,
             {"A cost of each year, spread over the months.",
              "Une dépense de chaque année, répartie sur les mois."},
             {"every year\n  {property tax} = 1 000", "chaque année\n  {taxe foncière} = 1 000"}, true},
            {{"once", "une fois"}, Type::Block,
             {"A cost that comes once: a repair, a move. The change of the costs does not apply to it.",
              "Une dépense qui vient une seule fois : une réparation, un déménagement. L'évolution des charges ne s'y applique pas."},
             {"once in January {2029}\n  repair = 2 000", "une fois en janvier {2029}\n  réparation = 2 000"}, true},
            {{"every 10 years", "tous les 10 ans"}, Type::Block,
             {"A cost that comes back after some years or months.",
              "Une dépense qui revient au bout de quelques années ou mois."},
             {"every {10} years\n  works = 8 000", "tous les {10} ans\n  travaux = 8 000"}, true},
            {{"income", "recettes"}, Type::Block,
             {"Money that comes in: a rent, a help. Put it before the time.",
              "De l'argent qui rentre : un loyer, une aide. Il se place avant le moment."},
             {"income every month\n  {rent received} = 700", "recettes chaque mois\n  {loyer reçu} = 700"}, true},
            {{"budget", "budget"}, Type::Block,
             {"Adds to the budget of the month: a raise, or less with a minus.",
              "S'ajoute au budget du mois : une augmentation, ou une baisse avec un moins."},
             {"budget every month from January {2030}\n  raise = 150", "budget chaque mois dès janvier {2030}\n  augmentation = 150"}, true},
            {{"before", "avant"}, Type::Moment,
             {"Up to a purchase or a month. If the purchase never comes, it goes on.",
              "Jusqu'à un achat ou un mois. Si l'achat n'arrive jamais, cela continue."},
             {"every month before \"{Flat}\"\n  rent = 700", "chaque mois avant \"{T2}\"\n  loyer = 700"}, true},
            {{"after, from", "après, dès"}, Type::Moment,
             {"From a purchase, a sale or a month, with a delay if you want: after \"Flat\" 2 years.",
              "À partir d'un achat, d'une vente ou d'un mois, avec un délai si vous voulez : après \"T2\" 2 ans."},
             {"every month after \"{Flat}\" 2 years\n  upkeep = 100", "chaque mois après \"{T2}\" 2 ans\n  entretien = 100"}, true},
            {{"for", "pendant"}, Type::Duration,
             {"How long it lasts.",
              "Combien de temps cela dure."},
             {"every month after \"Flat\" for {12} months\n  works = 300", "chaque mois après \"T2\" pendant {12} mois\n  travaux = 300"}, true},
        }},
        {"loan", {"Fields of a loan", "Champs d'un prêt"}, {
            {{"amount", "montant"}, Type::Amount,
             {"What you borrow. Leave it out for what the savings do not pay.",
              "Ce que vous empruntez. Sans lui : ce que l'épargne ne paie pas."},
             {"amount = {150 000}", "montant = {150 000}"}, true},
            {{"own money", "apport"}, Type::Amount,
             {"The savings to use. Leave it out to use all of them.",
              "L'épargne à utiliser. Sans lui : toute l'épargne."},
             {"own money = {20 000}", "apport = {20 000}"}, true},
            {{"rate", "taux"}, Type::Rate,
             {"The rate of the loan a year.",
              "Le taux du prêt, par an."},
             {"rate = {3,8 %}", "taux = {3,8 %}"}, true},
            {{"insurance", "assurance"}, Type::Rate,
             {"A year, on the amount of the loan.",
              "Par an, sur le montant du prêt."},
             {"insurance = {0,30 %}", "assurance = {0,30 %}"}, true},
            {{"duration", "durée"}, Type::Duration,
             {"In months or in years.",
              "En mois ou en années."},
             {"duration = {20 years}", "durée = {20 ans}"}, true},
            {{"payment", "mensualité"}, Type::Amount,
             {"In place of the duration, which the app then finds.",
              "À la place de la durée, que l'application trouve alors."},
             {"payment = {900}", "mensualité = {900}"}, true},
            {{"fees", "frais"}, Type::Amount,
             {"An amount, or a part of the loan in %.",
              "Un montant, ou une part du prêt en %."},
             {"fees = {1,2 %}", "frais = {1,2 %}"}, true},
            {{"maximum payment", "mensualité max"}, Type::Amount,
             {"The app says when the payment is above it.",
              "L'application prévient quand la mensualité le dépasse."},
             {"maximum payment = {35 %} * [#Monthly income]", "mensualité max = {35 %} * [#Revenus mensuels]"}, true},
            {{"latest end", "fin au plus tard"}, Type::Date,
             {"The app says when the loan ends after it.",
              "L'application prévient quand le prêt finit après."},
             {"latest end = {06/2050}", "fin au plus tard = {06/2050}"}, true},
        }},
        {"outlook", {"Fields of the outlook", "Champs du bilan"}, {
            {{"until", "jusqu'à"}, Type::Date,
             {"The month when the outlook ends.",
              "Le mois où le bilan s'arrête."},
             {"until = December {2035}", "jusqu'à = décembre {2035}"}, true},
            {{"duration", "durée"}, Type::Duration,
             {"In place of a date: after the first purchase.",
              "À la place d'une date : après le premier achat."},
             {"duration = {10 years}", "durée = {10 ans}"}, true},
            {{"budget a month", "budget par mois"}, Type::Amount,
             {"For the home and the savings, from today. What the home does not cost is put aside.",
              "Pour le logement et l'épargne, dès aujourd'hui. Ce que le logement ne coûte pas est mis de côté."},
             {"budget a month = {1 700}", "budget par mois = {1 700}"}, true},
            {{"savings a month", "épargne par mois"}, Type::Amount,
             {"In place of the budget: what you put aside while you pay the other solution (compare).",
              "À la place du budget : ce que vous mettez de côté en payant l'autre solution (comparer)."},
             {"savings a month = {900}", "épargne par mois = {900}"}, true},
            {{"return", "rendement"}, Type::Rate,
             {"Of all the savings, a year.",
              "De toute l'épargne, par an."},
             {"return = {3 %}", "rendement = {3 %}"}, true},
            {{"change of the prices", "évolution des prix"}, Type::Rate,
             {"Of what you bought, a year.",
              "De ce que vous avez acheté, par an."},
             {"change of the prices = {1 %}", "évolution des prix = {1 %}"}, true},
            {{"change of the costs", "évolution des charges"}, Type::Rate,
             {"Of the costs and the income that come back, a year.",
              "Des dépenses et des recettes qui reviennent, par an."},
             {"change of the costs = {2 %}", "évolution des charges = {2 %}"}, true},
            {{"change of the budget", "évolution du budget"}, Type::Rate,
             {"A year.",
              "Par an."},
             {"change of the budget = {1 %}", "évolution du budget = {1 %}"}, true},
        }},
        {"functions", {"Functions", "Fonctions"}, {
            {{"MIN(a; b)", "MIN(a; b)"}, Type::Number,
             {"The smallest value.",
              "La plus petite valeur."},
             {"MIN({100}; 200)", "MIN({100}; 200)"}, false},
            {{"MAX(a; b)", "MAX(a; b)"}, Type::Number,
             {"The largest value. MAX(0; …) is never below 0.",
              "La plus grande valeur. MAX(0; …) ne descend jamais sous 0."},
             {"MAX({0}; 200)", "MAX({0}; 200)"}, false},
            {{"SUM(a; b; …)", "SOMME(a; b; …)"}, Type::Number,
             {"The sum of the values.",
              "La somme des valeurs."},
             {"SUM({100}; 200)", "SOMME({100}; 200)"}, false},
            {{"IF(test; a; b)", "SI(test; a; b)"}, Type::Number,
             {"a when the test is true, b when it is not.",
              "a quand le test est vrai, b sinon."},
             {"IF({100} > 50; 1; 2)", "SI({100} > 50; 1; 2)"}, false},
            {{"ROUND(value)", "ARRONDI(valeur)"}, Type::Number,
             {"Rounds to a whole number.",
              "Arrondit à l'unité."},
             {"ROUND({1234,56})", "ARRONDI({1234,56})"}, false},
            {{"GROWTH(amount; rate; months)", "CROISSANCE(montant; taux; mois)"}, Type::Amount,
             {"An amount after some months, at a rate a year.",
              "Un montant après quelques mois, à un taux par an."},
             {"GROWTH({200 000}; 1 %; 24)", "CROISSANCE({200 000}; 1 %; 24)"}, false},
            {{"PAYMENT(amount; rate; months)", "MENSUALITE(montant; taux; mois)"}, Type::Amount,
             {"The payment a month of a loan.",
              "La mensualité d'un prêt."},
             {"PAYMENT({150 000}; 3,8 %; 240)", "MENSUALITE({150 000}; 3,8 %; 240)"}, false},
            {{"INTEREST([Loan]; months)", "INTERETS([Prêt]; mois)"}, Type::Amount,
             {"The interest paid in the first months of a loan.",
              "Les intérêts payés pendant les premiers mois d'un prêt."},
             {"INTEREST([{Loan}]; 24)", "INTERETS([{Prêt}]; 24)"}, false},
            {{"INSURANCE([Loan]; months)", "ASSURANCE([Prêt]; mois)"}, Type::Amount,
             {"The insurance paid in the first months of a loan.",
              "L'assurance payée pendant les premiers mois d'un prêt."},
             {"INSURANCE([{Loan}]; 24)", "ASSURANCE([{Prêt}]; 24)"}, false},
            {{"REMAINING([Loan]; months)", "CAPITAL_RESTANT([Prêt]; mois)"}, Type::Amount,
             {"What is left to pay back after some months.",
              "Ce qu'il reste à rembourser après quelques mois."},
             {"REMAINING([{Loan}]; 24)", "CAPITAL_RESTANT([{Prêt}]; 24)"}, false},
            {{"AT(value; months)", "A_LA_DATE(valeur; mois)"}, Type::Number,
             {"The outlook at another month than its end, in months from today.",
              "Le bilan à un autre mois que sa fin, en mois depuis aujourd'hui."},
             {"AT([outlook.savings]; {24})", "A_LA_DATE([bilan.épargne]; {24})"}, false},
        }},
        {"values", {"Values of the project", "Valeurs du projet"}, {
            {{"[Flat.price]", "[T2.prix]"}, Type::Number,
             {"A line of a purchase. In the same purchase, [price] is enough.",
              "Une ligne d'un achat. Dans le même achat, [prix] suffit."},
             {"[{Flat}.price]", "[{T2}.prix]"}, false},
            {{"[sale Flat.price]", "[vente T2.prix]"}, Type::Number,
             {"A line of a sale.",
              "Une ligne d'une vente."},
             {"[sale {Flat}.price]", "[vente {T2}.prix]"}, false},
            {{"[Flat.total]", "[T2.total]"}, Type::Amount,
             {"All the costs of a purchase, with its loan fees.",
              "Tous les frais d'un achat, avec les frais de prêt."},
             {"[{Flat}.total]", "[{T2}.total]"}, false},
            {{"[Flat.month]", "[T2.mois]"}, Type::Duration,
             {"When it comes, in months from today.",
              "Quand il arrive, en mois depuis aujourd'hui."},
             {"[{Flat}.month]", "[{T2}.mois]"}, false},
            {{"[Flat.left]", "[T2.reste]"}, Type::Amount,
             {"The savings that are left after it.",
              "L'épargne qu'il reste après lui."},
             {"[{Flat}.left]", "[{T2}.reste]"}, false},
            {{"[Flat.sale]", "[T2.vente]"}, Type::Amount,
             {"What its sale gives, less the rest of the loan.",
              "Ce que sa vente rapporte, moins le reste du prêt."},
             {"[{Flat}.sale]", "[{T2}.vente]"}, false},
            {{"[Flat.months kept]", "[T2.mois gardés]"}, Type::Duration,
             {"From the purchase to the sale.",
              "De l'achat à la vente."},
             {"[{Flat}.months kept]", "[{T2}.mois gardés]"}, false},
            {{"[Loan.payment]", "[Prêt.mensualité]"}, Type::Amount,
             {"The payment a month, with the insurance.",
              "La mensualité, avec l'assurance."},
             {"[{Loan}.payment]", "[{Prêt}.mensualité]"}, false},
            {{"[Loan.amount]", "[Prêt.montant]"}, Type::Amount,
             {"What is borrowed.",
              "Le montant emprunté."},
             {"[{Loan}.amount]", "[{Prêt}.montant]"}, false},
            {{"[Loan.cost]", "[Prêt.coût]"}, Type::Amount,
             {"The interest, the insurance and the fees.",
              "Les intérêts, l'assurance et les frais."},
             {"[{Loan}.cost]", "[{Prêt}.coût]"}, false},
            {{"[Loan.left to pay]", "[Prêt.reste dû]"}, Type::Amount,
             {"What is left to pay back at the sale.",
              "Ce qu'il reste à rembourser à la vente."},
             {"[{Loan}.left to pay]", "[{Prêt}.reste dû]"}, false},
            {{"[Loan.rate]", "[Prêt.taux]"}, Type::Rate,
             {"Its rate. Also .months, .interest, .insurance and .fees.",
              "Son taux. Il y a aussi .durée, .intérêts, .assurance et .frais."},
             {"[{Loan}.rate]", "[{Prêt}.taux]"}, false},
        }},
        {"results", {"Results of the outlook", "Résultats du bilan"}, {
            {{"[outlook.net worth]", "[bilan.patrimoine]"}, Type::Amount,
             {"The savings and the goods, less the loans. Also [Situation.net worth].",
              "L'épargne et les biens, moins les prêts. Il y a aussi [Situation.patrimoine]."},
             {"[outlook.net worth]", "[bilan.patrimoine]"}, false},
            {{"[outlook.savings]", "[bilan.épargne]"}, Type::Amount,
             {"What is put aside, with its return.",
              "Ce qui est mis de côté, avec son rendement."},
             {"[outlook.savings]", "[bilan.épargne]"}, false},
            {{"[outlook.goods]", "[bilan.biens]"}, Type::Amount,
             {"The value of what you still have.",
              "La valeur de ce que vous avez encore."},
             {"[outlook.goods]", "[bilan.biens]"}, false},
            {{"[outlook.loans]", "[bilan.prêts]"}, Type::Amount,
             {"What is left to pay back.",
              "Ce qu'il reste à rembourser."},
             {"[outlook.loans]", "[bilan.prêts]"}, false},
            {{"[outlook.paid]", "[bilan.déboursé]"}, Type::Amount,
             {"All that is paid since the start, less the income and the money of the sales.",
              "Tout ce qui est payé depuis le début, moins les recettes et l'argent des reventes."},
             {"[outlook.paid]", "[bilan.déboursé]"}, false},
            {{"[outlook.cost]", "[bilan.coût]"}, Type::Amount,
             {"What is lost for good: rent, interest, fees, loss on the prices.",
              "Ce qui est perdu pour de bon : loyer, intérêts, frais, perte sur les prix."},
             {"[outlook.cost]", "[bilan.coût]"}, false},
            {{"[outlook.put aside]", "[bilan.mis de côté]"}, Type::Amount,
             {"The budget less the costs, since the start.",
              "Le budget moins les dépenses, depuis le début."},
             {"[outlook.put aside]", "[bilan.mis de côté]"}, false},
            {{"[outlook.gains]", "[bilan.gains]"}, Type::Amount,
             {"The return of the savings since the start.",
              "Le rendement de l'épargne depuis le début."},
             {"[outlook.gains]", "[bilan.gains]"}, false},
        }},
        {"figures", {"Figures of the app", "Chiffres de l'application"}, {
            {{"[#Savings at the date]", "[#Épargne à la date]"}, Type::Amount,
             {"What you have when the purchase comes.",
              "Ce que vous avez quand l'achat arrive."},
             {"[#Savings at the date]", "[#Épargne à la date]"}, false},
            {{"[#Savings today]", "[#Épargne aujourd'hui]"}, Type::Amount,
             {"On the accounts of the project.",
              "Sur les comptes du projet."},
             {"[#Savings today]", "[#Épargne aujourd'hui]"}, false},
            {{"[#Monthly income]", "[#Revenus mensuels]"}, Type::Amount,
             {"The income at the top of the project.",
              "Le revenu en haut du projet."},
             {"[#Monthly income]", "[#Revenus mensuels]"}, false},
            {{"[#Monthly spending]", "[#Dépenses mensuelles]"}, Type::Amount,
             {"The average of your last months.",
              "La moyenne de vos derniers mois."},
             {"[#Monthly spending]", "[#Dépenses mensuelles]"}, false},
            {{"[#Net worth]", "[#Patrimoine]"}, Type::Amount,
             {"Your net worth of today, in the whole app.",
              "Votre patrimoine d'aujourd'hui, dans toute l'application."},
             {"[#Net worth]", "[#Patrimoine]"}, false},
            {{"[#Average return]", "[#Rendement moyen]"}, Type::Rate,
             {"Of the accounts of the project.",
              "Des comptes du projet."},
             {"[#Average return]", "[#Rendement moyen]"}, false},
        }},
        {"writing", {"Units and comments", "Unités et commentaires"}, {
            {{"# a comment", "# un commentaire"}, Type::Comment,
             {"It explains the line under it, or the line that it ends. The pages show it. Ctrl+/ puts a line in a comment.",
              "Il explique la ligne du dessous, ou celle qu'il termine. Les pages l'affichent. Ctrl+/ met une ligne en commentaire."},
             {"# {comment}", "# {commentaire}"}, true},
            {{"name (%) = …", "nom (%) = …"}, Type::Unit,
             {"The unit of the result, when the app does not find it: (€), (%), (months) or (number).",
              "L'unité du résultat, quand l'application ne la trouve pas : (€), (%), (mois) ou (nombre)."},
             {"{share} (%) = 0,5", "{part} (%) = 0,5"}, true},
        }},
    };
    return all;
}

} // namespace

QVariantList ProjectLibrary::words()
{
    QVariantList result;
    for (const Group& group : groups()) {
        QVariantList entries;
        for (const Entry& entry : group.entries) {
            entries.append(QVariantMap{{"label", shown(entry.label)}, {"type", typeText(entry.type)}, {"text", shown(entry.text)},
                                       {"insert", shown(entry.insert)}, {"alone", entry.alone}, {"line", 0}, {"value", QString()}});
        }
        result.append(QVariantMap{{"id", QString::fromLatin1(group.id)}, {"title", shown(group.title)}, {"entries", entries}});
    }
    return result;
}

QVariantList ProjectLibrary::names(const ProjectCase& project, const ProjectContext& context)
{
    using Section = Data::ProjectSection;
    const Data::Project& script = project.project();
    const ProjectSheet& sheet = project.sheet();
    QVariantList result;
    QVariantList entries;
    const auto add = [&entries](const QString& name, const QString& type, const QString& text, int line, const QString& value) {
        const QString reference = QStringLiteral("[%1]").arg(name);
        entries.append(QVariantMap{{"label", reference}, {"type", type}, {"text", text}, {"insert", reference}, {"alone", false}, {"line", line}, {"value", value}});
    };
    const auto close = [&](const QString& id, const QString& title) {
        if (!entries.isEmpty()) {
            result.append(QVariantMap{{"id", id}, {"title", title}, {"entries", entries}});
        }
        entries.clear();
    };
    const auto valueOf = [](const ProjectSheet::Value& value, Data::ProjectUnit unit) {
        return value.ok() ? ProjectText::value(value.number, unit) : shown({"to correct", "à corriger"});
    };
    const auto addLines = [&](int step, const QString& prefix) {
        for (const Data::ProjectLine& line : script.lines) {
            if (line.step == step && line.section != Section::Graph && (step > 0 || line.section == Section::Assumption)) {
                add(prefix + line.name, typeText(line.unit), line.note, line.id, valueOf(sheet.line(line.id), line.unit));
            }
        }
    };
    addLines(0, {});
    close(QStringLiteral("assumptions"), shown({"Assumptions", "Hypothèses"}));
    for (int step = 1; step <= script.events.size(); ++step) {
        const Data::ProjectEvent& event = script.events.at(step - 1);
        const QString name = (event.sale ? shown({"sale ", "vente "}) : QString()) + event.name;
        if (!event.sale) {
            const auto field = [&](ProjectSheet::EventField key, Type type, const Both& text, const ProjectSheet::Value& value, Data::ProjectUnit unit) {
                add(QStringLiteral("%1.%2").arg(event.name, ProjectSheet::nameOf(key)), typeText(type), shown(text), event.id, valueOf(value, unit));
            };
            field(ProjectSheet::EventField::Total, Type::Amount, {"all of its costs", "tous ses frais"}, sheet.total(Section::Cost, step), Data::ProjectUnit::Money);
            field(ProjectSheet::EventField::Month, Type::Duration, {"when it comes, from today", "quand il arrive, depuis aujourd'hui"}, sheet.month(step), Data::ProjectUnit::Months);
            field(ProjectSheet::EventField::Left, Type::Amount, {"the savings after it", "l'épargne après lui"}, sheet.left(step), Data::ProjectUnit::Money);
        }
        addLines(step, name + QLatin1Char('.'));
        for (const Data::ProjectLoan& loan : script.loans) {
            if (loan.step != step) {
                continue;
            }
            const ProjectSheet::LoanValue value = sheet.loan(loan.id);
            const auto field = [&](ProjectSheet::LoanField key, const Both& text, double number) {
                add(QStringLiteral("%1.%2").arg(loan.name, ProjectSheet::nameOf(key)), typeText(Type::Amount), shown(text), loan.id,
                    valueOf({number, value.error}, Data::ProjectUnit::Money));
            };
            field(ProjectSheet::LoanField::Amount, {"what is borrowed", "le montant emprunté"}, value.loan.amount);
            field(ProjectSheet::LoanField::Payment, {"a month, with the insurance", "par mois, avec l'assurance"}, value.loan.payment);
            field(ProjectSheet::LoanField::Cost, {"interest, insurance and fees", "intérêts, assurance et frais"}, value.cost);
        }
        close(QStringLiteral("event%1").arg(step), event.sale ? shown({"Sale: ", "Vente : "}) + event.name : shown({"Purchase: ", "Achat : "}) + event.name);
    }
    if (script.outlook.exists()) {
        for (int index = 0; index < script.situations.size(); ++index) {
            const Data::ProjectSituation& situation = script.situations.at(index);
            const ProjectSheet::Outlook outlook = sheet.situation(index).outlook();
            const ProjectSheet::Value net{outlook.months.isEmpty() ? 0 : outlook.months.last().net(), outlook.error};
            add(QStringLiteral("%1.%2").arg(situation.name, ProjectSheet::nameOf(ProjectSheet::OutlookField::NetWorth)), typeText(Type::Amount),
                shown({"at the end of the outlook", "à la fin du bilan"}), situation.id, valueOf(net, Data::ProjectUnit::Money));
        }
        close(QStringLiteral("situations"), shown({"Situations", "Situations"}));
    }
    for (const Data::ProjectLine& line : script.lines) {
        if (line.step == 0 && line.section != Section::Assumption && line.section != Section::Graph) {
            add(line.name, typeText(line.unit), line.note, line.id, valueOf(sheet.line(line.id), line.unit));
        }
    }
    close(QStringLiteral("results"), shown({"Other lines", "Autres lignes"}));
    for (const ProjectContext::Account& account : context.accounts) {
        add(QLatin1Char('@') + ProjectSheet::cleanName(account.name), typeText(Type::Amount),
            shown({"the balance of today", "le solde d'aujourd'hui"}), 0, ProjectText::money(account.balance));
    }
    close(QStringLiteral("accounts"), shown({"Your accounts", "Vos comptes"}));
    return result;
}
