// db_write_test — the writes of the table classes, on a temporary SQLite file.
//
//   #125  a null QString in an optional text column (DEFAULT '') is written
//         as '' instead of failing with "NOT NULL constraint failed"; the
//         Database refuses an empty required value (a name, a currency, an
//         account hash or its source, a checkpoint date) before any write,
//         with a message in lastError()
//   #34   a rename of a category, a subcategory, an account type or an account
//         category reaches every row that uses the name, all or nothing; the
//         controllers refuse a rename to a name that exists (any case)
//   #37   the controllers write their defaults once per database: not again
//         after "Reset Database", across restarts too; all or nothing, and a
//         write that fails is tried again at the next start
//   #38   "Reset to Mock Data" writes the sample transactions
//   #36   the balance history replays the rows in booking order (the
//         confirmation date), the order of the bank's own balance
//   #48   the amounts of a USD account are shown in $
//   #49   a statement that cannot be prepared logs the SQLite error; a write
//         that cannot start its own SQL transaction fails and writes nothing
//   #33   each amount is rounded to the cent before it is written; an amount
//         that is not a number or is too large is refused before any write
//   #47   an account hash is stored in lower case and found in any case; it
//         belongs to one account: a typed hash of another account is
//         refused (the status names it), a link moves it

#include "AccountController.h"
#include "CategoryController.h"
#include "CategoryRulesController.h"
#include "DatabaseManagementController.h"
#include "TransfersController.h"
#include "controllers/cashflow/RegularOperationsController.h"
#include "controllers/common/NetWorthScope.h"
#include "controllers/overview/NetWorthController.h"
#include "import/AssetHistoryImport.h"
#include "controllers/investments/InvestmentsController.h"
#include "controllers/investments/AssetDetailController.h"
#include "controllers/cashflow/CashFlowController.h"
#include "controllers/cashflow/CurrentAccountController.h"
#include "controllers/investments/PositionsController.h"
#include "controllers/investments/PriceUpdateController.h"
#include "controllers/investments/InvestmentOverviewController.h"
#include "controllers/projects/ProjectController.h"
#include "controllers/projects/ProjectResources.h"
#include "controllers/projects/ProjectTemplates.h"
#include "calc/ProjectScript.h"
#include "controllers/projects/ProjectLibrary.h"
#include "controllers/projects/ProjectScriptChecker.h"
#include "controllers/projects/ProjectText.h"
#include "controllers/projects/ProjectsController.h"
#include "controllers/savings/SavingsAccountController.h"
#include "controllers/savings/SavingsForecastController.h"
#include "controllers/savings/SavingsController.h"
#include "calc/NetWorthCalc.h"
#include "db/Database.h"
#include "market/SavedRates.h"
#include "models/DefaultAccounts.h"
#include "models/CategoryUpgrade.h"
#include "models/DefaultCategories.h"
#include "models/Account.h"
#include "models/Category.h"
#include "models/CategoryRule.h"
#include "models/Transaction.h"
#include "utils/Formatter.h"

#include <QDate>
#include <QHash>
#include <QRegularExpression>
#include <QMap>
#include <QSet>
#include <QSignalSpy>
#include <QScopeGuard>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QLocale>
#include <QTest>

#include <cmath>
#include <QTranslator>
#include <QScopeGuard>
#include <QVariantMap>

#include <algorithm>
#include <array>
#include <limits>
#include <utility>

namespace {

Data::AssetOperation buyOn(const QDate& date, double quantity, double unitPrice, double fees)
{
    Data::AssetOperation buy;
    buy.date = date;
    buy.kind = Data::AssetOperationKind::Buy;
    buy.quantity = quantity;
    buy.unitPrice = unitPrice;
    buy.fees = fees;
    return buy;
}

Data::Transaction transaction(const QString& name, const QString& category, const QString& subcategory)
{
    Data::Transaction tx;
    tx.operationDate    = QDate(2026, 3, 2);
    tx.confirmationDate = QDate(2026, 3, 2);
    tx.name             = name;
    tx.description      = name;
    tx.debit            = 10.0;
    tx.category         = category;
    tx.subcategory      = subcategory;
    tx.sourceTemplate   = QStringLiteral("test");
    return tx;
}

// category/subcategory of each saved transaction, by name.
// A row with its amounts, booked on `date`. The name makes each one different.
Data::Transaction booked(const QDate& date, double credit, double debit, double balanceAfter)
{
    Data::Transaction row = transaction(QStringLiteral("ROW ") + date.toString(Qt::ISODate), QString(), QString());
    row.operationDate = date;
    row.confirmationDate = date;
    row.credit = credit;
    row.debit = debit;
    row.balanceAfter = balanceAfter;
    return row;
}

QHash<QString, QPair<QString, QString>> categoriesByName(int accountId)
{
    QHash<QString, QPair<QString, QString>> result;
    for (const Data::Transaction& tx : Database::instance().transactionsForAccount(accountId)) {
        result.insert(tx.name, {tx.category, tx.subcategory});
    }
    return result;
}

int categoryId(const QString& name)
{
    for (const Data::Category& category : Database::instance().loadCategories()) {
        if (category.name == name) {
            return category.id;
        }
    }
    return -1;
}

int subcategoryId(const QString& category, const QString& name)
{
    for (const Data::Category& c : Database::instance().loadCategories()) {
        if (c.name != category) {
            continue;
        }
        for (const Data::Subcategory& s : c.subcategories) {
            if (s.name == name) {
                return s.id;
            }
        }
    }
    return -1;
}

int indexOfName(const QVariantList& list, const QString& name)
{
    for (int i = 0; i < list.size(); ++i) {
        if (list.at(i).toMap().value(QStringLiteral("name")).toString() == name) {
            return i;
        }
    }
    return -1;
}

// The side of an internal transfer that is a row of `transactions`.
Data::TransferSide transactionSide(int id)
{
    return {Data::TransferSource::Transaction, id};
}

} // namespace

class DbWriteTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanupTestCase();

    void optionalTextCanBeNull();
    void emptyRequiredValuesAreRefused();
    void categoryRenameReachesTransactionsAndRules();
    void subcategoryRenameStaysInItsCategory();
    void accountTypeAndCategoryRenamesReachAccounts();
    void renameIsAllOrNothing();
    void categoryControllerRefusesADuplicateName();
    void accountControllerRefusesADuplicateName();
    void accountTabsColorNameAndOrder();
    void defaultsAreWrittenOncePerDatabase();
    void defaultsAreAllOrNothing();
    void defaultCategoriesAreAFullSet();
    void categoryResetsKeepWhatStillExists();
    void categoryUpgradeMovesTheOldDefaults();
    void categoryUpgradeKnowsTheNamesOfTheLanguage();
    void accountTypeAndCategoryResetsClearTheOthers();
    void mockDataHasTheSampleTransactions();
    void balanceHistoryFollowsTheBookingOrder();
    void usdAccountShowsItsCurrency();
    void currentBalanceFollowsTheValuations();
    void netWorthConvertsTheAccountsInDollars();
    void spendingIsComparedWithTheSamePeriod();
    void openingBalanceIsNotAChange();
    void prepareErrorIsLogged();
    void writeWithoutItsTransactionFails();
    void amountsAreWrittenToTheCent();
    void invalidAmountsAreRefused();
    void editMovesTheLaterBalances();
    void editReadsTheTypedValues();
    void categoryRulesAreListedChangedAndRemoved();
    void tagCanBeOnTwoAccounts();
    void netWorthFlagIsSaved();
    void transferIsConfirmedRefusedAndMarked();
    void investmentAssetsAreSavedAndChecked();
    void investmentsPageWorksOnTheAssets();
    void assetPageShowsOneLine();
    void positionsAreGroupedAndFiltered();
    void positionsGiveTheGainsOfAYear();
    void pricesAreUpdatedOnTheUpdateTab();
    void historyTabChangesAnOperation();
    void assetHistoryTextIsParsed();
    void assetHistoryIsImported();
    void accountKindIsSavedAndChecked();
    void assetCategoriesAreSeededRenamedAndRemoved();
    void savingsOperationsMoveTheBalance();
    void cashFlowOfOneAccount();
    void regularOperationsOfTheCurrentAccounts();
    void currentAccountDetails();
    void investmentAccountDetails();
    void savingsValuationsAreChecked();
    void projectsAreSavedAndEdited();
    void projectTemplatesHaveNoError();
    void projectScriptDefinesTheProject();
    void projectShowsOneSituation();
    void projectLibraryIsTrue();
    void projectResourcesAreSafeLinks();
    void savingsRateAndCeilingDriveTheForecast();
    void transferIsLinkedToATrade();
    void roundUpsAreApartFromTheTransfers();
    void startingBalanceOfASavingsAccount();
    void removedTransferReopensItsOtherSide();

private:
    QTemporaryDir m_dir;
};

void DbWriteTest::initTestCase()
{
    QVERIFY(m_dir.isValid());
    // The exchange rates are in the settings: not in those of the computer.
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.filePath(QStringLiteral("settings")));
    QVERIFY2(Database::instance().open(m_dir.filePath(QStringLiteral("test.db"))),
             qPrintable(Database::instance().lastError()));
}

void DbWriteTest::init()
{
    QVERIFY2(Database::instance().resetAll(), qPrintable(Database::instance().lastError()));
}

void DbWriteTest::cleanupTestCase()
{
    // Close the file before QTemporaryDir removes it (Windows keeps an open
    // file).
    Database::instance().close();
}

void DbWriteTest::optionalTextCanBeNull()
{
    Database& db = Database::instance();
    const QString null;
    QVERIFY(null.isNull());

    // AccountsTable: type, category and notes (DEFAULT '').
    const int account = db.addAccount(QStringLiteral("Checking"), null, null, QStringLiteral("EUR"), null);
    QVERIFY2(account >= 0, qPrintable(db.lastError()));
    QVERIFY2(db.updateAccount(account, QStringLiteral("Current"), null, null, QStringLiteral("EUR"), null,
                              Data::AccountKind::Current),
             qPrintable(db.lastError()));
    // AccountBalanceCheckpointsTable: note (DEFAULT '').
    QVERIFY2(db.addBalanceCheckpoint(account, QDate(2026, 3, 1), 100.0, null) >= 0, qPrintable(db.lastError()));

    const QVector<Data::Account> accounts = db.loadAccounts();
    QCOMPARE(accounts.size(), qsizetype(1));
    QCOMPARE(accounts.at(0).name, QStringLiteral("Current"));
    QCOMPARE(accounts.at(0).type, QStringLiteral(""));
    QCOMPARE(accounts.at(0).category, QStringLiteral(""));
    QCOMPARE(accounts.at(0).notes, QStringLiteral(""));
    const QVector<Data::AccountBalanceCheckpoint> checkpoints = db.loadBalanceCheckpoints(account);
    QCOMPARE(checkpoints.size(), qsizetype(1));
    QCOMPARE(checkpoints.at(0).note, QStringLiteral(""));
}

void DbWriteTest::emptyRequiredValuesAreRefused()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QStringLiteral(""),
                                      QStringLiteral("EUR"), QStringLiteral(""));
    const int category = db.addCategory(QStringLiteral("Groceries"), QStringLiteral("#a6e3a1"));
    const int subcategory = db.addSubcategory(category, QStringLiteral("Supermarket"), QStringLiteral("#a6e3a1"));
    const int accountCategory = db.addAccountCategory(QStringLiteral("Savings"), QStringLiteral("#89b4fa"));
    const int accountType = db.addAccountType(QStringLiteral("PEA"));
    QVERIFY(account >= 0 && category >= 0 && subcategory >= 0 && accountCategory >= 0 && accountType >= 0);

    const QString emptyName = QStringLiteral("The name is empty.");
    const QString empty = QStringLiteral("");
    // A null name, an empty name and a name of spaces only.
    for (const QString& name : {QString(), empty, QStringLiteral("  ")}) {
        QCOMPARE(db.addCategory(name, QStringLiteral("#a6e3a1")), -1);
        QCOMPARE(db.lastError(), emptyName);
        QVERIFY(!db.renameCategory(category, name));
        QCOMPARE(db.lastError(), emptyName);
        QCOMPARE(db.addSubcategory(category, name, QStringLiteral("#a6e3a1")), -1);
        QCOMPARE(db.lastError(), emptyName);
        QVERIFY(!db.renameSubcategory(subcategory, name));
        QCOMPARE(db.lastError(), emptyName);
        QCOMPARE(db.addAccount(name, QStringLiteral("CCP"), empty, QStringLiteral("EUR"), empty), -1);
        QCOMPARE(db.lastError(), emptyName);
        QVERIFY(!db.updateAccount(account, name, QStringLiteral("CCP"), empty, QStringLiteral("EUR"), empty,
                                         Data::AccountKind::Current));
        QCOMPARE(db.lastError(), emptyName);
        QCOMPARE(db.addAccountCategory(name, QStringLiteral("#89b4fa")), -1);
        QCOMPARE(db.lastError(), emptyName);
        QVERIFY(!db.renameAccountCategory(accountCategory, name));
        QCOMPARE(db.lastError(), emptyName);
        QCOMPARE(db.addAccountType(name), -1);
        QCOMPARE(db.lastError(), emptyName);
        QVERIFY(!db.renameAccountType(accountType, name));
        QCOMPARE(db.lastError(), emptyName);
        QCOMPARE(db.addAccountHash(account, name, QStringLiteral("manual")), -1);
        QCOMPARE(db.lastError(), QStringLiteral("The account hash is empty."));
        QCOMPARE(db.addAccountHash(account, QStringLiteral("hash"), name), -1);
        QCOMPARE(db.lastError(), QStringLiteral("The source of the account hash is empty."));
        QCOMPARE(db.addAccount(QStringLiteral("Savings"), QStringLiteral("CCP"), empty, name, empty), -1);
        QCOMPARE(db.lastError(), QStringLiteral("The currency is empty."));
        QVERIFY(!db.updateAccount(account, QStringLiteral("Checking"), QStringLiteral("CCP"), empty, name, empty,
                                         Data::AccountKind::Current));
        QCOMPARE(db.lastError(), QStringLiteral("The currency is empty."));
    }
    QCOMPARE(db.addBalanceCheckpoint(account, QDate(), 100.0, empty), -1);
    QCOMPARE(db.lastError(), QStringLiteral("The date of the checkpoint is not valid."));

    // Nothing was written, and no name changed.
    const QVector<Data::Category> categories = db.loadCategories();
    QCOMPARE(categories.size(), qsizetype(1));
    QCOMPARE(categories.at(0).name, QStringLiteral("Groceries"));
    QCOMPARE(categories.at(0).subcategories.size(), qsizetype(1));
    QCOMPARE(categories.at(0).subcategories.at(0).name, QStringLiteral("Supermarket"));
    const QVector<Data::Account> accounts = db.loadAccounts();
    QCOMPARE(accounts.size(), qsizetype(1));
    QCOMPARE(accounts.at(0).name, QStringLiteral("Checking"));
    QVERIFY(accounts.at(0).hashes.isEmpty());
    const QVector<Data::AccountCategory> accountCategories = db.loadAccountCategories();
    QCOMPARE(accountCategories.size(), qsizetype(1));
    QCOMPARE(accountCategories.at(0).name, QStringLiteral("Savings"));
    const QVector<Data::AccountType> accountTypes = db.loadAccountTypes();
    QCOMPARE(accountTypes.size(), qsizetype(1));
    QCOMPARE(accountTypes.at(0).name, QStringLiteral("PEA"));
    QVERIFY(db.loadBalanceCheckpoints(account).isEmpty());
}

void DbWriteTest::categoryRenameReachesTransactionsAndRules()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QStringLiteral(""),
                                      QStringLiteral("EUR"), QStringLiteral(""));
    const int groceries = db.addCategory(QStringLiteral("Groceries"), QStringLiteral("#a6e3a1"));
    QVERIFY(db.addSubcategory(groceries, QStringLiteral("Supermarket"), QStringLiteral("#a6e3a1")) >= 0);
    QVERIFY(db.addCategory(QStringLiteral("Leisure"), QStringLiteral("#89b4fa")) >= 0);
    QVERIFY(db.insertTransactions(account, {
        transaction(QStringLiteral("CARREFOUR"), QStringLiteral("Groceries"), QStringLiteral("Supermarket")),
        transaction(QStringLiteral("CINEMA"), QStringLiteral("Leisure"), QStringLiteral("")),
    }));
    QVERIFY(db.addCategoryRule(QStringLiteral("CARREFOUR"), QStringLiteral("Groceries"), QStringLiteral("Supermarket")) >= 0);

    QVERIFY2(db.renameCategory(groceries, QStringLiteral("Food")), qPrintable(db.lastError()));

    const auto rows = categoriesByName(account);
    QCOMPARE(rows.value(QStringLiteral("CARREFOUR")).first, QStringLiteral("Food"));
    QCOMPARE(rows.value(QStringLiteral("CARREFOUR")).second, QStringLiteral("Supermarket"));
    QCOMPARE(rows.value(QStringLiteral("CINEMA")).first, QStringLiteral("Leisure"));
    const QVector<Data::CategoryRule> rules = db.loadCategoryRules();
    QCOMPARE(rules.size(), qsizetype(1));
    QCOMPARE(rules.at(0).category, QStringLiteral("Food"));
    QCOMPARE(categoryId(QStringLiteral("Food")), groceries);
}

void DbWriteTest::subcategoryRenameStaysInItsCategory()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QStringLiteral(""),
                                      QStringLiteral("EUR"), QStringLiteral(""));
    const int groceries = db.addCategory(QStringLiteral("Groceries"), QStringLiteral("#a6e3a1"));
    const int leisure = db.addCategory(QStringLiteral("Leisure"), QStringLiteral("#89b4fa"));
    const int sub = db.addSubcategory(groceries, QStringLiteral("Other"), QStringLiteral("#a6e3a1"));
    QVERIFY(db.addSubcategory(leisure, QStringLiteral("Other"), QStringLiteral("#89b4fa")) >= 0);
    QVERIFY(db.insertTransactions(account, {
        transaction(QStringLiteral("MARKET"), QStringLiteral("Groceries"), QStringLiteral("Other")),
        transaction(QStringLiteral("BOWLING"), QStringLiteral("Leisure"), QStringLiteral("Other")),
    }));
    QVERIFY(db.addCategoryRule(QStringLiteral("MARKET"), QStringLiteral("Groceries"), QStringLiteral("Other")) >= 0);
    QVERIFY(db.addCategoryRule(QStringLiteral("BOWLING"), QStringLiteral("Leisure"), QStringLiteral("Other")) >= 0);

    QVERIFY2(db.renameSubcategory(sub, QStringLiteral("Market")), qPrintable(db.lastError()));

    const auto rows = categoriesByName(account);
    QCOMPARE(rows.value(QStringLiteral("MARKET")).second, QStringLiteral("Market"));
    QCOMPARE(rows.value(QStringLiteral("BOWLING")).second, QStringLiteral("Other"));
    for (const Data::CategoryRule& rule : db.loadCategoryRules()) {
        QCOMPARE(rule.subcategory, rule.category == QStringLiteral("Groceries") ? QStringLiteral("Market")
                                                                                : QStringLiteral("Other"));
    }
    QCOMPARE(subcategoryId(QStringLiteral("Groceries"), QStringLiteral("Market")), sub);
}

void DbWriteTest::accountTypeAndCategoryRenamesReachAccounts()
{
    Database& db = Database::instance();
    const int ccp = db.addAccountType(QStringLiteral("CCP"));
    QVERIFY(db.addAccountType(QStringLiteral("PEA")) >= 0);
    const int daily = db.addAccountCategory(QStringLiteral("Day-to-day"), QStringLiteral("#a6e3a1"));
    QVERIFY(db.addAccountCategory(QStringLiteral("Savings"), QStringLiteral("#89b4fa")) >= 0);
    QVERIFY(db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QStringLiteral("Day-to-day"),
                          QStringLiteral("EUR"), QStringLiteral("")) >= 0);
    QVERIFY(db.addAccount(QStringLiteral("Shares"), QStringLiteral("PEA"), QStringLiteral("Savings"),
                          QStringLiteral("EUR"), QStringLiteral("")) >= 0);

    QVERIFY2(db.renameAccountType(ccp, QStringLiteral("Current account")), qPrintable(db.lastError()));
    QVERIFY2(db.renameAccountCategory(daily, QStringLiteral("Everyday")), qPrintable(db.lastError()));

    for (const Data::Account& account : db.loadAccounts()) {
        if (account.name == QStringLiteral("Checking")) {
            QCOMPARE(account.type, QStringLiteral("Current account"));
            QCOMPARE(account.category, QStringLiteral("Everyday"));
        } else {
            QCOMPARE(account.type, QStringLiteral("PEA"));
            QCOMPARE(account.category, QStringLiteral("Savings"));
        }
    }
}

void DbWriteTest::renameIsAllOrNothing()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QStringLiteral(""),
                                      QStringLiteral("EUR"), QStringLiteral(""));
    const int groceries = db.addCategory(QStringLiteral("Groceries"), QStringLiteral("#a6e3a1"));
    QVERIFY(db.insertTransactions(account, {
        transaction(QStringLiteral("CARREFOUR"), QStringLiteral("Groceries"), QStringLiteral("")),
    }));
    // The update of the transactions fails, as a locked file would make it.
    // resetAll() in init() drops the table, and its triggers.
    QSqlQuery query(db.sqlDatabase());
    QVERIFY2(query.exec(QStringLiteral("CREATE TRIGGER fd_test_fail BEFORE UPDATE ON transactions"
                                       " BEGIN SELECT RAISE(ABORT, 'forced by the test'); END;")),
             qPrintable(query.lastError().text()));

    QVERIFY(!db.renameCategory(groceries, QStringLiteral("Food")));
    QCOMPARE(categoryId(QStringLiteral("Groceries")), groceries);   // the category keeps its name
    QCOMPARE(categoryId(QStringLiteral("Food")), -1);
    QCOMPARE(categoriesByName(account).value(QStringLiteral("CARREFOUR")).first, QStringLiteral("Groceries"));
}

void DbWriteTest::categoryControllerRefusesADuplicateName()
{
    Database& db = Database::instance();
    QVERIFY(db.addCategory(QStringLiteral("Groceries"), QStringLiteral("#a6e3a1")) >= 0);
    QVERIFY(db.addCategory(QStringLiteral("Leisure"), QStringLiteral("#89b4fa")) >= 0);
    CategoryController controller;   // not empty: no seed
    const int leisure = indexOfName(controller.categories(), QStringLiteral("Leisure"));
    QVERIFY(leisure >= 0);

    controller.renameCategory(leisure, QStringLiteral("groceries"));
    QCOMPARE(controller.statusLevel(), QStringLiteral("warning"));
    QCOMPARE(categoryId(QStringLiteral("groceries")), -1);
    QVERIFY(categoryId(QStringLiteral("Leisure")) >= 0);

    // A change of case only is a rename.
    controller.renameCategory(leisure, QStringLiteral("LEISURE"));
    QCOMPARE(controller.statusLevel(), QStringLiteral("success"));
    QVERIFY(categoryId(QStringLiteral("LEISURE")) >= 0);
}

// The right click on the tab of a savings account: the colour of its type, its
// name, the order of the accounts.
void DbWriteTest::accountTabsColorNameAndOrder()
{
    Database& db = Database::instance();
    QVERIFY(db.addAccountType(QStringLiteral("Livret A")) >= 0);
    const auto add = [&db](const char* name, const char* type, Data::AccountKind kind) {
        return db.addAccount(QLatin1String(name), QLatin1String(type), QString(), QStringLiteral("EUR"), QString(), kind);
    };
    const int mine = add("Mine", "Livret A", Data::AccountKind::Savings);
    const int shares = add("Shares", "PEA", Data::AccountKind::Investment);
    const int kids = add("Kids", "Livret A", Data::AccountKind::Savings);
    const int none = add("No type", "", Data::AccountKind::Savings);
    AccountController controller;    // not empty: no seed
    const auto valueOf = [&controller](int accountId, const char* key) {
        return controller.accounts().at(controller.indexOfAccount(accountId)).toMap().value(QLatin1String(key)).toString();
    };
    const auto order = [](const QVector<Data::Account>& accounts) {
        QVector<int> ids;
        for (const Data::Account& account : accounts) { ids.append(account.id); }
        return ids;
    };

    // The default colour, then the one of the user, on each account of the type.
    const QString automatic = controller.defaultAccountTypeColor(QStringLiteral("Livret A"));
    QCOMPARE(valueOf(mine, "typeColor"), automatic);
    QVERIFY(!valueOf(shares, "typeColor").isEmpty());   // a type out of the list
    QVERIFY(valueOf(none, "typeColor").isEmpty());
    QVERIFY(controller.setAccountTypeColor(0, QStringLiteral("#112233")));
    QCOMPARE(valueOf(mine, "typeColor"), QStringLiteral("#112233"));
    QCOMPARE(valueOf(kids, "typeColor"), QStringLiteral("#112233"));
    QCOMPARE(db.loadAccountTypes().first().color, QStringLiteral("#112233"));
    QVERIFY(controller.setAccountTypeColor(0, automatic));
    QVERIFY(db.loadAccountTypes().first().color.isEmpty());

    // The name: not the one of another account, and the rest stays.
    QVERIFY(!controller.renameAccount(kids, QStringLiteral("mine")));
    QVERIFY(!controller.renameAccount(kids, QStringLiteral("  ")));
    QVERIFY(controller.renameAccount(kids, QStringLiteral("Children")));
    QCOMPARE(valueOf(kids, "name"), QStringLiteral("Children"));
    QCOMPARE(valueOf(kids, "type"), QStringLiteral("Livret A"));

    // The savings accounts share their places: the investment one does not move.
    QVERIFY(controller.reorderAccounts({none, kids, mine}));
    const QVector<int> expected = {none, shares, kids, mine};
    QCOMPARE(order(db.loadAccounts()), expected);
    QCOMPARE(controller.indexOfAccount(mine), 3);
    // A new account goes to the end.
    const int added = add("New", "", Data::AccountKind::Savings);
    QCOMPARE(db.loadAccounts().last().id, added);
    // An unknown account, an account twice, a missing one: refused.
    QVERIFY(!controller.reorderAccounts({mine, 9999}));
    QVERIFY(!db.setAccountOrder({mine, mine, kids, none, added}));
    QVERIFY(!db.setAccountOrder({mine}));
}

void DbWriteTest::accountControllerRefusesADuplicateName()
{
    Database& db = Database::instance();
    QVERIFY(db.addAccountType(QStringLiteral("CCP")) >= 0);
    QVERIFY(db.addAccountType(QStringLiteral("PEA")) >= 0);
    QVERIFY(db.addAccountCategory(QStringLiteral("Savings"), QStringLiteral("#89b4fa")) >= 0);
    QVERIFY(db.addAccountCategory(QStringLiteral("Investments"), QStringLiteral("#cba6f7")) >= 0);
    QVERIFY(db.addAccount(QStringLiteral("Shares"), QStringLiteral("PEA"), QStringLiteral("Investments"),
                          QStringLiteral("EUR"), QStringLiteral("")) >= 0);
    AccountController controller;    // not empty: no seed

    const int pea = indexOfName(controller.accountTypes(), QStringLiteral("PEA"));
    controller.renameAccountType(pea, QStringLiteral("ccp"));
    QCOMPARE(controller.statusLevel(), QStringLiteral("warning"));
    controller.renameAccountType(pea, QStringLiteral("Stocks"));
    QCOMPARE(controller.statusLevel(), QStringLiteral("success"));

    const int investments = indexOfName(controller.accountCategories(), QStringLiteral("Investments"));
    controller.renameAccountCategory(investments, QStringLiteral("SAVINGS"));
    QCOMPARE(controller.statusLevel(), QStringLiteral("warning"));
    controller.renameAccountCategory(investments, QStringLiteral("Markets"));
    QCOMPARE(controller.statusLevel(), QStringLiteral("success"));

    // The controller's own list of accounts follows the rename too.
    const QVariantMap shares = controller.accounts().at(indexOfName(controller.accounts(), QStringLiteral("Shares"))).toMap();
    QCOMPARE(shares.value(QStringLiteral("type")).toString(), QStringLiteral("Stocks"));
    QCOMPARE(shares.value(QStringLiteral("category")).toString(), QStringLiteral("Markets"));
}

void DbWriteTest::defaultsAreWrittenOncePerDatabase()
{
    Database& db = Database::instance();
    db.close();
    // Back to the file of the other tests at the end, also when a check fails.
    const auto reopen = qScopeGuard([this, &db]() {
        db.close();
        db.open(m_dir.filePath(QStringLiteral("test.db")));
    });
    const QString path = m_dir.filePath(QStringLiteral("first-run.db"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));

    {
        // First run: the defaults are written.
        CategoryController categories;
        AccountController accounts;
        QCOMPARE(categories.categories().size(), Data::defaultCategories().size());
        QVERIFY(!accounts.accounts().isEmpty());
        QVERIFY(!accounts.accountTypes().isEmpty());
    }

    QVERIFY(db.resetAll());
    {
        // The same session after "Reset Database": a controller made now
        // (a page opened after the reset) does not write them again.
        CategoryController categories;
        AccountController accounts;
        QVERIFY(categories.categories().isEmpty());
        QVERIFY(accounts.accounts().isEmpty());
        QVERIFY(accounts.accountTypes().isEmpty());
    }

    // The next start.
    db.close();
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    {
        CategoryController categories;
        AccountController accounts;
        QVERIFY(categories.categories().isEmpty());
        QVERIFY(accounts.accounts().isEmpty());
    }
}

void DbWriteTest::defaultsAreAllOrNothing()
{
    Database& db = Database::instance();
    db.close();
    const auto reopen = qScopeGuard([this, &db]() {
        db.close();
        db.open(m_dir.filePath(QStringLiteral("test.db")));
    });
    QVERIFY2(db.open(m_dir.filePath(QStringLiteral("failed-first-run.db"))), qPrintable(db.lastError()));

    {
        // The account categories are written after the account types. Their
        // write fails, as a full disk would make it.
        QSqlQuery query(db.sqlDatabase());
        QVERIFY2(query.exec(QStringLiteral("CREATE TRIGGER fd_test_fail BEFORE INSERT ON account_categories"
                                           " BEGIN SELECT RAISE(ABORT, 'forced by the test'); END;")),
                 qPrintable(query.lastError().text()));
        AccountController accounts;
        QVERIFY(accounts.accountTypes().isEmpty());
        QVERIFY(db.loadAccountTypes().isEmpty());   // rolled back
        QVERIFY(!db.defaultsWritten(Database::Defaults::Accounts));
        QVERIFY(query.exec(QStringLiteral("DROP TRIGGER fd_test_fail;")));
    }

    // The next start tries again, and writes all of them.
    AccountController accounts;
    QCOMPARE(accounts.accountTypes().size(), qsizetype(8));
    QCOMPARE(accounts.accountCategories().size(), qsizetype(4));
    QCOMPARE(accounts.accounts().size(), qsizetype(6));
    QVERIFY(db.defaultsWritten(Database::Defaults::Accounts));
}

void DbWriteTest::mockDataHasTheSampleTransactions()
{
    DatabaseManagementController controller;
    controller.resetToMock();
    QCOMPARE(controller.statusLevel(), QStringLiteral("success"));
    const QVector<Data::Account> accounts = Database::instance().loadAccounts();
    QCOMPARE(accounts.size(), qsizetype(6));
    QCOMPARE(accounts.at(0).name, QStringLiteral("Checking — Bank A"));
    QCOMPARE(Database::instance().transactionCountForAccount(accounts.at(0).id), 6);
}

void DbWriteTest::balanceHistoryFollowsTheBookingOrder()
{
    // Opening balance 1 000 on 03/01; a transfer of -100 booked on 03/01
    // (bank balance 900); a card payment of -50 made on 02/27 and booked on
    // 03/02 (bank balance 850). Before #36, the replay started from the card
    // row (the oldest operation date): 900, 850, then 750.
    Database& db = Database::instance();
    QVERIFY(db.addAccountType(QStringLiteral("CCP")) >= 0);
    const int withStart = db.addAccount(QStringLiteral("With start"), QStringLiteral("CCP"), QStringLiteral(""),
                                        QStringLiteral("EUR"), QStringLiteral(""));
    const int withoutStart = db.addAccount(QStringLiteral("Without start"), QStringLiteral("CCP"), QStringLiteral(""),
                                           QStringLiteral("EUR"), QStringLiteral(""));
    QVERIFY(db.addBalanceCheckpoint(withStart, QDate(2026, 3, 1), 1000.0, QStringLiteral("Statement start")) >= 0);
    Data::Transaction transfer = transaction(QStringLiteral("TRANSFER"), QStringLiteral(""), QStringLiteral(""));
    transfer.operationDate = QDate(2026, 3, 1);
    transfer.confirmationDate = QDate(2026, 3, 1);
    transfer.debit = 100.0;
    transfer.balanceAfter = 900.0;
    Data::Transaction card = transaction(QStringLiteral("CARD"), QStringLiteral(""), QStringLiteral(""));
    card.operationDate = QDate(2026, 2, 27);
    card.confirmationDate = QDate(2026, 3, 2);
    card.debit = 50.0;
    card.balanceAfter = 850.0;
    QVERIFY(db.insertTransactions(withStart, {transfer, card}));
    QVERIFY(db.insertTransactions(withoutStart, {transfer, card}));

    for (const int account : {withStart, withoutStart}) {
        CurrentAccountController page;
        page.setMonths(0);
        page.setAccountId(account);
        // The balance at the end of each day, from 1 to 2 March (then today).
        const QVariantList balances = page.balances();
        QVERIFY(balances.size() >= 2);
        QCOMPARE(page.fromIso(), QStringLiteral("2026-03-01"));
        QCOMPARE(balances.at(0).toDouble(), 900.0);
        QCOMPARE(balances.at(1).toDouble(), 850.0);
        QCOMPARE(balances.last().toDouble(), 850.0);
        QCOMPARE(page.operations().first().toMap().value(QStringLiteral("balanceText")).toString(), Fmt::money(850.0));
    }
}

void DbWriteTest::usdAccountShowsItsCurrency()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("Brokerage"), QStringLiteral("CTO"), QStringLiteral(""),
                                      QStringLiteral("USD"), QStringLiteral(""));
    QVERIFY(account >= 0);
    Data::Transaction dividend = transaction(QStringLiteral("DIVIDEND"), QStringLiteral(""), QStringLiteral(""));
    dividend.debit = 0.0;
    dividend.credit = 12.5;
    dividend.balanceAfter = 112.5;
    QVERIFY(db.insertTransactions(account, {dividend}));
    AccountController controller;
    const int index = indexOfName(controller.accounts(), QStringLiteral("Brokerage"));
    QVERIFY(index >= 0);

    const QVariantMap row = controller.transactionsForAccount(index).first().toMap();
    QCOMPARE(row.value(QStringLiteral("creditText")).toString(), Fmt::money(12.5, Fmt::Currency::USD, true));
    QCOMPARE(row.value(QStringLiteral("balanceText")).toString(), Fmt::money(112.5, Fmt::Currency::USD));
    CurrentAccountController page;
    page.setAccountId(account);
    QCOMPARE(page.currencySymbol(), QStringLiteral("$"));
    const QString balance = page.kpis().first().toMap().value(QStringLiteral("value")).toString();
    QVERIFY2(balance.endsWith(QLatin1Char('$')), qPrintable(balance));
}

void DbWriteTest::currentBalanceFollowsTheValuations()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("Livret"), QStringLiteral("Livret A"), QStringLiteral("Savings"),
                                      QStringLiteral("EUR"), QString(), Data::AccountKind::Savings);
    QVERIFY(account >= 0);
    QVERIFY(db.insertTransactions(account, {booked(QDate(2026, 1, 5), 100, 0, 1100), booked(QDate(2026, 3, 5), 50, 0, 1150)}));
    // The bank said 1 120 on 1 February: 20 that no row explains.
    QVERIFY(db.addBalanceCheckpoint(account, QDate(2026, 2, 1), 1120.0, QString()) >= 0);
    CurrentAccountController page;
    page.setMonths(0);
    page.setAccountId(account);
    QCOMPARE(page.kpis().first().toMap().value(QStringLiteral("value")).toString(), Fmt::money(1170.0));
    QVERIFY(page.balances().contains(QVariant(1120.0)));
    QCOMPARE(page.balances().last().toDouble(), 1170.0);
}

void DbWriteTest::netWorthConvertsTheAccountsInDollars()
{
    Database& db = Database::instance();
    const QDate today = QDate::currentDate();
    const int euros = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QString(), QStringLiteral("EUR"), QString());
    const int dollars = db.addAccount(QStringLiteral("US account"), QStringLiteral("CCP"), QString(), QStringLiteral("USD"), QString());
    QVERIFY(euros >= 0 && dollars >= 0);
    QVERIFY(db.addBalanceCheckpoint(euros, today.addYears(-2), 1000.0, QString()) >= 0);
    QVERIFY(db.addBalanceCheckpoint(dollars, today.addYears(-2), 500.0, QString()) >= 0);

    // No rate: the account is left out and named, never added as euros.
    QSettings().clear();
    NetWorthController controller;
    const auto total = [&controller] { return controller.kpis().first().toMap().value(QStringLiteral("value")).toString(); };
    QCOMPARE(total(), Fmt::money(1000.0));
    QVERIFY(controller.rateNote().value(QStringLiteral("warning")).toBool());
    QVERIFY(controller.rateNote().value(QStringLiteral("text")).toString().contains(QStringLiteral("US account")));
    QCOMPARE(controller.accountCards().size(), qsizetype(2));
    // The account that a click on the card opens.
    QCOMPARE(controller.accountCards().at(0).toMap().value(QStringLiteral("accountId")).toInt(), euros);
    QCOMPARE(controller.accountCards().at(1).toMap().value(QStringLiteral("accountId")).toInt(), dollars);
    QCOMPARE(controller.accountCards().at(1).toMap().value(QStringLiteral("balanceText")).toString(),
             Fmt::money(500.0, Fmt::Currency::USD));

    SavedRates::save(QStringLiteral("USD"), 1.25, today);
    SavedRates::save(QStringLiteral("USD"), 2.0, today.addDays(-3)); // older: ignored
    SavedRates::save(QStringLiteral("USD"), -1.0, today);
    QCOMPARE(SavedRates::rate(QStringLiteral("USD")).perEuro, 1.25);
    controller.reload();
    QCOMPARE(total(), Fmt::money(1400.0));
    QVERIFY(!controller.rateNote().value(QStringLiteral("warning")).toBool());
    QVERIFY(!controller.rateNote().value(QStringLiteral("text")).toString().isEmpty());

    // Cash Flow: the total in euros, the tab of the account in dollars.
    QVERIFY(db.insertTransactions(dollars, {booked(today, 0, 50, 450)}));
    CashFlowController flow;
    QCOMPARE(flow.expenseValues().last().toDouble(), 40.0);
    flow.setAccountId(dollars);
    QCOMPARE(flow.expenseValues().last().toDouble(), 50.0);
    QCOMPARE(flow.balance(), 450.0);
    QCOMPARE(flow.biggestRows().first().toMap().value(QStringLiteral("amount")).toString(),
             Fmt::money(50.0, Fmt::Currency::USD));
    QSettings().clear();
}

void DbWriteTest::spendingIsComparedWithTheSamePeriod()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QString(), QStringLiteral("EUR"), QString());
    QVERIFY(account >= 0);
    const QDate today = QDate::currentDate();
    const QDate sameDay = today.addYears(-1);
    QVector<Data::Transaction> rows = {booked(sameDay, 0, 30, 970), booked(today, 0, 50, 920)};
    // The day after, last year: not in the period (on 31 December it is this year).
    if (sameDay.addDays(1).year() == sameDay.year()) {
        rows.append(booked(sameDay.addDays(1), 0, 400, 0));
    }
    QVERIFY(db.insertTransactions(account, rows));
    NetWorthController controller;
    QCOMPARE(controller.categoryComparison().size(), qsizetype(1));
    const QVariantMap row = controller.categoryComparison().first().toMap();
    QCOMPARE(row.value(QStringLiteral("lastYearText")).toString(), Fmt::money(30.0));
    QCOMPARE(row.value(QStringLiteral("thisYearText")).toString(), Fmt::money(50.0));
    QVERIFY(controller.lastYearLabel().contains(QString::number(sameDay.year())));
    // The bars of the years: one for each column of the table, the last one to date.
    QCOMPARE(controller.yearSavings().size(), controller.yearLabels().size());
    QCOMPARE(controller.yearGains().size(), controller.yearLabels().size());
    QCOMPARE(controller.yearSavings().last().toDouble(), -50.0);
}

void DbWriteTest::openingBalanceIsNotAChange()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("LDDS"), QStringLiteral("LDDS"), QStringLiteral("Savings"),
                                      QStringLiteral("EUR"), QString(), Data::AccountKind::Savings);
    QVERIFY(account >= 0);
    // 8 000 were there before the first row of today.
    QVERIFY(db.insertTransactions(account, {booked(QDate::currentDate(), 400, 0, 8400)}));
    SavingsController savings;
    const QVariantMap paidIn = savings.kpis().at(1).toMap();
    QCOMPARE(paidIn.value(QStringLiteral("value")).toString(), Fmt::money(8400.0));
    QVERIFY(paidIn.value(QStringLiteral("sub")).toString().contains(Fmt::money(400.0, true)));
    QCOMPARE(savings.accountRows().first().toMap().value(QStringLiteral("paidInText")).toString(), Fmt::money(8400.0));
    QCOMPARE(savings.accountRows().first().toMap().value(QStringLiteral("gainTone")).toInt(), 0);
    NetWorthController overview;
    for (const int kpi : {1, 2}) { // this month, over 12 months
        QVERIFY2(overview.kpis().at(kpi).toMap().value(QStringLiteral("value")).toString().startsWith(Fmt::money(400.0, true)),
                 qPrintable(overview.kpis().at(kpi).toMap().value(QStringLiteral("value")).toString()));
    }
}

void DbWriteTest::prepareErrorIsLogged()
{
    Database& db = Database::instance();
    // init() makes the table again for the next test.
    QSqlQuery query(db.sqlDatabase());
    QVERIFY(query.exec(QStringLiteral("DROP TABLE account_types;")));

    // The real error, not "Parameter count mismatch" from exec().
    QTest::ignoreMessage(QtWarningMsg,
                         QRegularExpression(QStringLiteral("^\\[AccountTypesTable\\] insert prepare error: "
                                                           "no such table: account_types")));
    QCOMPARE(db.addAccountType(QStringLiteral("CCP")), -1);
}

void DbWriteTest::writeWithoutItsTransactionFails()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QStringLiteral(""),
                                      QStringLiteral("EUR"), QStringLiteral(""));
    QVERIFY(account >= 0);

    // A transaction is open, so the BEGIN of the write fails. Before #49 the
    // write went on without its own transaction, and its COMMIT committed
    // the open one.
    QSqlDatabase connection = db.sqlDatabase();
    QVERIFY(connection.transaction());
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("removeAccount: cannot start a transaction")));
    QVERIFY(!db.removeAccount(account));
    QVERIFY2(db.lastError().contains(QStringLiteral("cannot start a transaction")), qPrintable(db.lastError()));
    QVERIFY(!db.resetAll());
    QVERIFY2(db.lastError().startsWith(QStringLiteral("Failed to start the reset")), qPrintable(db.lastError()));
    QVERIFY(connection.rollback());

    // Nothing was removed or reset.
    const QVector<Data::Account> accounts = db.loadAccounts();
    QCOMPARE(accounts.size(), qsizetype(1));
    QCOMPARE(accounts.at(0).id, account);
}

void DbWriteTest::amountsAreWrittenToTheCent()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QStringLiteral(""),
                                      QStringLiteral("EUR"), QStringLiteral(""));
    QVERIFY(account >= 0);
    Data::Transaction row = transaction(QStringLiteral("SHOP"), QStringLiteral(""), QStringLiteral(""));
    row.debit = 12.344;           // a typed amount
    row.balanceAfter = 0.1 + 0.2; // 0.30000000000000004
    QVERIFY2(db.insertTransactions(account, {row}), qPrintable(db.lastError()));
    QVERIFY2(db.addBalanceCheckpoint(account, QDate(2026, 3, 1), 1250.006, QStringLiteral("")) >= 0,
             qPrintable(db.lastError()));

    // Exact comparisons: the stored doubles are the ones of whole cents.
    Data::Transaction saved = db.transactionsForAccount(account).first();
    QVERIFY(saved.debit == 12.34);
    QVERIFY(saved.balanceAfter == 0.3);
    QVERIFY(db.loadBalanceCheckpoints(account).first().balance == 1250.01);

    // The edit dialog of the Transactions page.
    saved.debit = 7.006;
    saved.credit = 0.004;
    QVERIFY2(db.updateTransaction(saved), qPrintable(db.lastError()));
    const Data::Transaction updated = db.transactionsForAccount(account).first();
    QVERIFY(updated.debit == 7.01);
    QVERIFY(updated.credit == 0.0);
}

void DbWriteTest::invalidAmountsAreRefused()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QStringLiteral(""),
                                      QStringLiteral("EUR"), QStringLiteral(""));
    QVERIFY(account >= 0);
    const QString refused = QStringLiteral("An amount is not a number, or it is too large.");
    const std::array<double, 4> invalid = {
        std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity(), 2e13,
    };
    for (const double amount : invalid) {
        Data::Transaction row = transaction(QStringLiteral("BAD"), QStringLiteral(""), QStringLiteral(""));
        row.balanceAfter = amount;
        QVERIFY(!db.insertTransactions(account, {row}));
        QCOMPARE(db.lastError(), refused);
        QVERIFY(!db.saveImport(account, {row}, QString(), {}));
        QCOMPARE(db.lastError(), refused);

        Data::AccountBalanceCheckpoint checkpoint;
        checkpoint.accountId = account;
        checkpoint.date = QDate(2026, 3, 31);
        checkpoint.balance = amount;
        QVERIFY(!db.saveImport(account, {transaction(QStringLiteral("GOOD"), QStringLiteral(""), QStringLiteral(""))},
                               QString(), {checkpoint}));
        QCOMPARE(db.lastError(), refused);
        QVERIFY(db.addBalanceCheckpoint(account, QDate(2026, 3, 1), amount, QStringLiteral("")) < 0);
        QCOMPARE(db.lastError(), refused);
    }
    QCOMPARE(db.transactionCountForAccount(account), 0);
    QVERIFY(db.loadBalanceCheckpoints(account).isEmpty());

    // An update with such an amount changes nothing.
    QVERIFY(db.insertTransactions(account, {transaction(QStringLiteral("GOOD"), QStringLiteral(""), QStringLiteral(""))}));
    Data::Transaction saved = db.transactionsForAccount(account).first();
    saved.credit = 2e13;
    QVERIFY(!db.updateTransaction(saved));
    QCOMPARE(db.lastError(), refused);
    QVERIFY(db.transactionsForAccount(account).first().credit == 0.0);

    // The dialogs of the accounts pages say why.
    AccountController controller;
    const int index = indexOfName(controller.accounts(), QStringLiteral("Checking"));
    QVERIFY(index >= 0);
    QVERIFY(!controller.addBalanceCheckpoint(index, QStringLiteral("2026-03-01"), 2e13, QStringLiteral("")));
    QVERIFY2(controller.statusText().contains(QStringLiteral("not a number, or it is too large")),
             qPrintable(controller.statusText()));
    QVERIFY(!controller.updateTransaction(saved.id, QStringLiteral("2026-03-02"), QStringLiteral("2026-03-02"),
                                          saved.name, saved.description,
                                          QStringLiteral("20000000000000"), QString(), QString(), QString()));
    QVERIFY2(controller.statusText().contains(QStringLiteral("not a number, or it is too large")),
             qPrintable(controller.statusText()));
    QVERIFY(db.loadBalanceCheckpoints(account).isEmpty());
}

void DbWriteTest::editMovesTheLaterBalances()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QStringLiteral(""),
                                      QStringLiteral("EUR"), QStringLiteral(""));
    // 500.00 before the first row. The row of the 9th was not kept: a jump of -5.00.
    QVERIFY(db.insertTransactions(account, {booked(QDate(2026, 3, 2), 0.0, 20.0, 480.0),
                                            booked(QDate(2026, 3, 5), 0.0, 30.0, 450.0),
                                            booked(QDate(2026, 3, 10), 100.0, 0.0, 545.0),
                                            booked(QDate(2026, 4, 3), 0.0, 45.0, 500.0)}));
    // The start (before the rows of its day) and the end of the March statement.
    QVERIFY(db.addBalanceCheckpoint(account, QDate(2026, 3, 2), 500.0, QString()) >= 0);
    QVERIFY(db.addBalanceCheckpoint(account, QDate(2026, 3, 31), 545.0, QString()) >= 0);
    const auto balances = [&db, account]() {
        QMap<QString, double> result;
        for (const Data::Transaction& row : db.transactionsForAccount(account)) {
            result.insert(row.name.right(5), row.balanceAfter);
        }
        return result;
    };
    const auto rowOf = [&db, account](const QString& day) {
        for (const Data::Transaction& row : db.transactionsForAccount(account)) {
            if (row.name.endsWith(day)) {
                return row;
            }
        }
        return Data::Transaction{};
    };

    // An amount: the row and the later ones move, up to the checkpoint.
    Data::Transaction edited = rowOf(QStringLiteral("03-05"));
    edited.debit = 35.0;
    QVERIFY2(db.updateTransaction(edited), qPrintable(db.lastError()));
    QCOMPARE(balances(), (QMap<QString, double>{{"03-02", 480.0}, {"03-05", 445.0}, {"03-10", 540.0}, {"04-03", 500.0}}));

    // The first row: the balance before it stays 500.00.
    edited = rowOf(QStringLiteral("03-02"));
    edited.debit = 10.0;
    QVERIFY(db.updateTransaction(edited));
    QCOMPARE(balances(), (QMap<QString, double>{{"03-02", 490.0}, {"03-05", 455.0}, {"03-10", 550.0}, {"04-03", 500.0}}));

    // A date: the first row goes after the second one.
    edited.confirmationDate = QDate(2026, 3, 6);
    QVERIFY(db.updateTransaction(edited));
    QCOMPARE(balances(), (QMap<QString, double>{{"03-02", 455.0}, {"03-05", 465.0}, {"03-10", 550.0}, {"04-03", 500.0}}));

    // Only the text: no balance moves.
    edited.category = QStringLiteral("Food");
    const auto before = balances();
    QVERIFY(db.updateTransaction(edited));
    QCOMPARE(balances(), before);

    edited.id = 9999;
    QVERIFY(!db.updateTransaction(edited));
}

void DbWriteTest::editReadsTheTypedValues()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QStringLiteral(""),
                                      QStringLiteral("EUR"), QStringLiteral(""));
    QVERIFY(db.insertTransactions(account, {booked(QDate(2026, 3, 2), 0.0, 20.0, 480.0)}));
    const int id = db.transactionsForAccount(account).first().id;
    AccountController controller;
    const auto save = [&controller, id](const char* booking, const char* operation, const char* debit, const char* credit) {
        return controller.updateTransaction(id, QString::fromLatin1(booking), QString::fromLatin1(operation),
                                            QStringLiteral("ROW"), QString(), QString::fromLatin1(debit),
                                            QString::fromLatin1(credit), QString(), QString());
    };
    QVERIFY(save("2026-03-02", "", "1 234,56", ""));
    QCOMPARE(db.transactionsForAccount(account).first().debit, 1234.56);
    // Refused, and the row stays as it was.
    QVERIFY(!save("2026-03-02", "", "12 euros", ""));
    QVERIFY(!save("2026-03-02", "", "-12", ""));
    QVERIFY(!save("02/03/2026", "2026-03-02", "12", ""));
    QVERIFY(!save("", "", "12", ""));
    QCOMPARE(db.transactionsForAccount(account).first().debit, 1234.56);
    QCOMPARE(db.transactionsForAccount(account).first().confirmationDate, QDate(2026, 3, 2));
}

void DbWriteTest::categoryRulesAreListedChangedAndRemoved()
{
    Database& db = Database::instance();
    const int food = db.addCategory(QStringLiteral("Food"), QStringLiteral("#f9e2af"));
    QVERIFY(db.addSubcategory(food, QStringLiteral("Bakery"), QStringLiteral("#f9e2af")) >= 0);
    QVERIFY(db.addCategoryRule(QStringLiteral("SNCF"), QStringLiteral("Gone"), QString()) >= 0);
    QVERIFY(db.addCategoryRule(QStringLiteral("BOULANGERIE"), QStringLiteral("Food"), QString()) >= 0);

    CategoryRulesController controller;
    QCOMPARE(controller.rules().size(), qsizetype(2));
    const QVariantMap bakery = controller.rules().at(0).toMap(); // by pattern
    const QVariantMap train = controller.rules().at(1).toMap();
    QCOMPARE(bakery.value(QStringLiteral("pattern")).toString(), QStringLiteral("BOULANGERIE"));
    QVERIFY(!bakery.value(QStringLiteral("missing")).toBool());
    QVERIFY(train.value(QStringLiteral("missing")).toBool());

    const int id = bakery.value(QStringLiteral("id")).toInt();
    QVERIFY(!controller.changeTarget(id, QString(), QString()));
    QVERIFY(!controller.changeTarget(9999, QStringLiteral("Food"), QString()));
    QVERIFY(controller.changeTarget(id, QStringLiteral("Food"), QStringLiteral("Bakery")));
    QCOMPARE(controller.rules().at(0).toMap().value(QStringLiteral("id")).toInt(), id); // the same rule
    QCOMPARE(controller.rules().at(0).toMap().value(QStringLiteral("subcategory")).toString(), QStringLiteral("Bakery"));

    QVERIFY(controller.removeRule(id));
    QCOMPARE(controller.rules().size(), qsizetype(1));
    QCOMPARE(db.loadCategoryRules().size(), qsizetype(1));
}

void DbWriteTest::tagCanBeOnTwoAccounts()
{
    Database& db = Database::instance();
    const int checking = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QStringLiteral(""),
                                       QStringLiteral("EUR"), QStringLiteral(""));
    const int savings = db.addAccount(QStringLiteral("Savings"), QStringLiteral("CCP"), QStringLiteral(""),
                                      QStringLiteral("EUR"), QStringLiteral(""));
    QVERIFY(checking >= 0 && savings >= 0);

    // Typed in upper case: stored in lower case, found in any case.
    QVERIFY2(db.addAccountHash(checking, QStringLiteral(" 0C "), QStringLiteral("manual")) >= 0,
             qPrintable(db.lastError()));
    QCOMPARE(db.loadAccounts().first().hashes.first().hash, QStringLiteral("0c"));
    QVERIFY(db.accountHasHash(checking, QStringLiteral("0C")));
    QCOMPARE(db.accountOfHash(QStringLiteral("0C")), checking);

    // Not a tag: a 64-character fingerprint of before v0.3.0, 3 characters,
    // not hexadecimal.
    for (const QString& wrong : {QStringLiteral("ABCDEF0123456789").repeated(4), QStringLiteral("0c0"),
                                 QStringLiteral("zz")}) {
        QCOMPARE(db.addAccountHash(savings, wrong, QStringLiteral("manual")), -1);
        QCOMPARE(db.lastError(), QStringLiteral("An account tag has 2 hexadecimal characters (0-9, a-f)."));
        QVERIFY(!db.linkAccountHash(savings, wrong, QStringLiteral("auto")));
    }
    QCOMPARE(db.addAccountHash(checking, QStringLiteral("0c"), QStringLiteral("manual")), -1);
    QCOMPARE(db.lastError(), QStringLiteral("The account already has this tag."));

    // Many bank accounts have the same tag: a link adds it, the other
    // account keeps it, and a second link changes nothing.
    QVERIFY2(db.linkAccountHash(savings, QStringLiteral("0C"), QStringLiteral("auto")), qPrintable(db.lastError()));
    QVERIFY(db.linkAccountHash(savings, QStringLiteral("0c"), QStringLiteral("auto")));
    QVERIFY(db.accountHasHash(checking, QStringLiteral("0c")));
    QVERIFY(db.accountHasHash(savings, QStringLiteral("0c")));
    QSqlQuery query(db.sqlDatabase());
    QVERIFY(query.exec(QStringLiteral("SELECT COUNT(*) FROM account_hashes;")) && query.next());
    QCOMPARE(query.value(0).toInt(), 2);
    query.finish();

    // The controller: "Link this account" once, then "Forget link".
    AccountController controller;
    const int checkingIndex = indexOfName(controller.accounts(), QStringLiteral("Checking"));
    QVERIFY(checkingIndex >= 0);
    QVERIFY(!controller.linkAccountHash(checkingIndex, QStringLiteral("0c"))); // already linked
    QVERIFY(controller.linkAccountHash(checkingIndex, QStringLiteral("a7")));
    QVERIFY(controller.accountHasHash(checkingIndex, QStringLiteral("a7")));
    controller.forgetImportLink(checkingIndex);
    QVERIFY2(controller.statusText().startsWith(QStringLiteral("✓")), qPrintable(controller.statusText()));
    QVERIFY(!db.accountHasHash(checking, QStringLiteral("0c")));
    QVERIFY(!db.accountHasHash(checking, QStringLiteral("a7")));
    QVERIFY(db.accountHasHash(savings, QStringLiteral("0c")));
    QVERIFY(!controller.accounts().at(checkingIndex).toMap().value(QStringLiteral("linked")).toBool());
}

void DbWriteTest::netWorthFlagIsSaved()
{
    // #206: an account is in the net worth by default; the flag is saved.
    Database& db = Database::instance();
    const int joint = db.addAccount(QStringLiteral("Joint"), QStringLiteral("CCP"), QStringLiteral(""),
                                    QStringLiteral("EUR"), QStringLiteral(""));
    QVERIFY(joint >= 0);
    QVERIFY(db.loadAccounts().constLast().inNetWorth);
    QVERIFY2(db.setAccountInNetWorth(joint, false), qPrintable(db.lastError()));
    QVERIFY(!db.loadAccounts().constLast().inNetWorth);
    QVERIFY(!db.setAccountInNetWorth(joint + 100, false)); // no such account

    AccountController controller;
    const int index = indexOfName(controller.accounts(), QStringLiteral("Joint"));
    QVERIFY(index >= 0);
    QVERIFY(!controller.accounts().at(index).toMap().value(QStringLiteral("inNetWorth")).toBool());
    controller.setInNetWorth(index, true);
    QVERIFY(controller.accounts().at(index).toMap().value(QStringLiteral("inNetWorth")).toBool());
    QVERIFY(db.loadAccounts().constLast().inNetWorth);
}

void DbWriteTest::transferIsConfirmedRefusedAndMarked()
{
    // #207: the transfer_id of the rows.
    Database& db = Database::instance();
    const int checking = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QStringLiteral(""),
                                       QStringLiteral("EUR"), QStringLiteral(""));
    const int livret = db.addAccount(QStringLiteral("Livret A"), QStringLiteral("Livret A"), QStringLiteral(""),
                                     QStringLiteral("EUR"), QStringLiteral(""), Data::AccountKind::Savings);
    QVERIFY(checking >= 0 && livret >= 0);
    const auto make = [](const QDate& date, double debit, double credit) {
        Data::Transaction transaction;
        transaction.operationDate = date;
        transaction.confirmationDate = date;
        transaction.name = QStringLiteral("TRANSFER");
        transaction.debit = debit;
        transaction.credit = credit;
        return transaction;
    };
    const QDate day(2026, 3, 10);
    QVERIFY(db.insertTransactions(checking, {make(day, 500.0, 0.0), make(day, 20.0, 0.0)}));
    QVERIFY(db.insertTransactions(livret, {make(day.addDays(2), 0.0, 500.0), make(day, 0.0, 20.0)}));
    const auto idOf = [&](int account, double amount) {
        for (const Data::Transaction& transaction : db.transactionsForAccount(account)) {
            if (transaction.debit == amount || transaction.credit == amount) {
                return transaction.id;
            }
        }
        return -1;
    };
    const int debit = idOf(checking, 500.0);
    const int credit = idOf(livret, 500.0);
    const auto transferIdOf = [&](int id) {
        for (const Data::Transaction& transaction : db.allTransactions()) {
            if (transaction.id == id) {
                return transaction.transferId;
            }
        }
        return -99;
    };
    QCOMPARE(transferIdOf(debit), 0);

    QVERIFY2(db.confirmTransfer(transactionSide(debit), transactionSide(credit)), qPrintable(db.lastError()));
    QCOMPARE(transferIdOf(debit), debit);
    QCOMPARE(transferIdOf(credit), debit);

    // A refused pair is not suggested again, and each side stays not decided.
    QVERIFY(db.refuseTransfer(transactionSide(idOf(checking, 20.0)), transactionSide(idOf(livret, 20.0))));
    QCOMPARE(transferIdOf(idOf(checking, 20.0)), 0);
    QCOMPARE(db.loadTransferRefusals().size(), qsizetype(1));

    // Off on one side: both sides are not a transfer any more.
    QVERIFY(db.setInternalTransfer(credit, false));
    QCOMPARE(transferIdOf(debit), Data::kNotATransfer);
    QCOMPARE(transferIdOf(credit), Data::kNotATransfer);
    // On alone: the row is its own transfer.
    QVERIFY(db.setInternalTransfer(credit, true));
    QCOMPARE(transferIdOf(credit), credit);
    QVERIFY(!db.setInternalTransfer(999999, true));

    // The controller of the page: no suggestion is left (all decided).
    TransfersController controller;
    controller.refresh();
    QCOMPARE(controller.suggestions().size(), qsizetype(0));
    QCOMPARE(controller.transfers().size(), qsizetype(1));
    QVERIFY(!controller.transfers().first().toMap().value(QStringLiteral("complete")).toBool());
    QVERIFY(controller.cancelTransfer(credit));
    QCOMPARE(controller.transfers().size(), qsizetype(0));
}

void DbWriteTest::defaultCategoriesAreAFullSet()
{
    // The defaults have the kinds of money that a user needs from the start:
    // income, investments, subscriptions… Names are unique, colours are
    // valid, and the subcategories of a category have different shades.
    const QVector<Data::DefaultCategory> defaults = Data::defaultCategories();
    QStringList names;
    for (const Data::DefaultCategory& category : defaults) {
        names << category.name;
        QVERIFY2(QRegularExpression(QStringLiteral("^#[0-9a-f]{6}$")).match(category.color).hasMatch(),
                 qPrintable(category.color));
        QSet<QString> subNames;
        QSet<QString> shades;
        for (const Data::DefaultSubcategory& sub : category.subcategories) {
            QVERIFY2(QRegularExpression(QStringLiteral("^#[0-9a-f]{6}$")).match(sub.color).hasMatch(),
                     qPrintable(sub.name + QLatin1Char(' ') + sub.color));
            subNames.insert(sub.name);
            shades.insert(sub.color);
        }
        QCOMPARE(subNames.size(), category.subcategories.size());
        QCOMPARE(shades.size(), category.subcategories.size());
        if (!category.subcategories.isEmpty()) {
            QCOMPARE(category.subcategories.first().color, category.color);
        }
    }
    QCOMPARE(QSet<QString>(names.cbegin(), names.cend()).size(), names.size());
    for (const char* expected : {"Income", "Housing", "Subscriptions", "Savings and investments", "Health", "Other"}) {
        QVERIFY2(names.contains(QLatin1String(expected)), expected);
    }
    // The Savings page finds the interest by the word "Interest" (#211).
    const auto income = std::find_if(defaults.cbegin(), defaults.cend(), [](const Data::DefaultCategory& c) {
        return c.name == QLatin1String("Income");
    });
    QVERIFY(std::any_of(income->subcategories.cbegin(), income->subcategories.cend(),
                        [](const Data::DefaultSubcategory& sub) { return sub.name == QLatin1String("Interest and dividends"); }));
    // Only the subcategories of the savings and the investments are transfers.
    for (const Data::DefaultCategory& category : defaults) {
        for (const Data::DefaultSubcategory& sub : category.subcategories) {
            QCOMPARE(sub.internalTransfer, category.name == QLatin1String("Savings and investments"));
        }
    }
}

void DbWriteTest::categoryResetsKeepWhatStillExists()
{
    // The two category resets of Database management: the accounts and the
    // transactions stay; a transaction keeps a category that still exists.
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QStringLiteral(""),
                                      QStringLiteral("EUR"), QStringLiteral(""));
    const int shopping = db.addCategory(QStringLiteral("Shopping"), QStringLiteral("#a6e3a1"));
    QVERIFY(db.addSubcategory(shopping, QStringLiteral("Supermarket"), QStringLiteral("#a6e3a1")) >= 0);
    QVERIFY(db.addSubcategory(shopping, QStringLiteral("Organic shop"), QStringLiteral("#a6e3a1")) >= 0);
    QVERIFY(db.addCategory(QStringLiteral("My own"), QStringLiteral("#89b4fa")) >= 0);
    QVERIFY(db.insertTransactions(account, {
        transaction(QStringLiteral("CARREFOUR"), QStringLiteral("Shopping"), QStringLiteral("Supermarket")),
        transaction(QStringLiteral("BIOCOOP"), QStringLiteral("Shopping"), QStringLiteral("Organic shop")),
        transaction(QStringLiteral("CLUB"), QStringLiteral("My own"), QStringLiteral("")),
    }));
    QVERIFY(db.addCategoryRule(QStringLiteral("CARREFOUR"), QStringLiteral("Shopping"), QStringLiteral("Supermarket")) >= 0);
    QVERIFY(db.addCategoryRule(QStringLiteral("BIOCOOP"), QStringLiteral("Shopping"), QStringLiteral("Organic shop")) >= 0);
    QVERIFY(db.addCategoryRule(QStringLiteral("CLUB"), QStringLiteral("My own"), QStringLiteral("")) >= 0);

    // Reset to the defaults (the test runs in English): Shopping and
    // Shopping/Supermarket exist there, "Organic shop" and "My own" do not.
    Database::CategoryResetStats stats;
    QVERIFY2(db.replaceCategories(Data::defaultCategories(), stats), qPrintable(db.lastError()));
    QCOMPARE(db.loadCategories().size(), Data::defaultCategories().size());
    auto rows = categoriesByName(account);
    QCOMPARE(rows.value(QStringLiteral("CARREFOUR")), qMakePair(QStringLiteral("Shopping"), QStringLiteral("Supermarket")));
    QCOMPARE(rows.value(QStringLiteral("BIOCOOP")), qMakePair(QStringLiteral("Shopping"), QString()));
    QCOMPARE(rows.value(QStringLiteral("CLUB")), qMakePair(QString(), QString()));
    QCOMPARE(stats.uncategorizedTransactions, 1);
    QCOMPARE(stats.removedRules, 1);
    QVector<Data::CategoryRule> rules = db.loadCategoryRules();
    QCOMPARE(rules.size(), qsizetype(2));
    for (const Data::CategoryRule& rule : rules) {
        QCOMPARE(rule.category, QStringLiteral("Shopping"));
        QCOMPARE(rule.subcategory, rule.pattern == QLatin1String("CARREFOUR") ? QStringLiteral("Supermarket") : QString());
    }

    // Remove all: no category, no rule, every transaction uncategorized; the
    // account and its 3 transactions stay.
    DatabaseManagementController controller;
    QSignalSpy reset(&controller, &DatabaseManagementController::databaseReset);
    controller.resetCategories();
    QCOMPARE(reset.count(), 1);
    QVERIFY2(controller.statusText().startsWith(QStringLiteral("✓")), qPrintable(controller.statusText()));
    QVERIFY(db.loadCategories().isEmpty());
    QVERIFY(db.loadCategoryRules().isEmpty());
    rows = categoriesByName(account);
    QCOMPARE(rows.size(), qsizetype(3));
    for (const auto& pair : std::as_const(rows)) {
        QCOMPARE(pair, qMakePair(QString(), QString()));
    }

    // And back to the defaults from the controller.
    controller.resetCategoriesToDefaults();
    QCOMPARE(reset.count(), 2);
    QCOMPARE(db.loadCategories().size(), Data::defaultCategories().size());
}

// French-like names for the default categories: "Rent" becomes "fr:Rent".
class FakeFrench : public QTranslator
{
public:
    [[nodiscard]] bool isEmpty() const override { return false; }
    [[nodiscard]] QString translate(const char* context, const char* source, const char*, int) const override
    {
        return qstrcmp(context, "DefaultCategories") == 0 ? QStringLiteral("fr:") + QLatin1String(source) : QString();
    }
};

void DbWriteTest::categoryUpgradeMovesTheOldDefaults()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QStringLiteral(""),
                                      QStringLiteral("EUR"), QStringLiteral(""));
    const auto add = [&db](const char* category, const char* color, const QStringList& subcategories) {
        const int id = db.addCategory(QLatin1String(category), QLatin1String(color));
        for (const QString& sub : subcategories) {
            QVERIFY(db.addSubcategory(id, sub, QStringLiteral("#123456")) >= 0);
        }
    };
    // Old defaults, a subcategory of the user in one of them, a colour of the
    // user, and a category of the user. "Shopping" was removed by the user.
    add("Groceries", "#94e2d5", {QStringLiteral("Supermarket"), QStringLiteral("Bakery"), QStringLiteral("Organic shop")});
    add("Health", "#010203", {QStringLiteral("Doctor"), QStringLiteral("Health insurance")});
    add("Transfers", "#89b4fa", {QStringLiteral("To my savings"), QStringLiteral("Cash withdrawal")});
    add("Pets", "#89b4fa", {QStringLiteral("Vet")});
    QVERIFY(!QTest::currentTestFailed());
    const auto row = [](const char* name, const char* category, const char* subcategory) {
        return transaction(QLatin1String(name), QLatin1String(category), QLatin1String(subcategory));
    };
    QVERIFY(db.insertTransactions(account, {
        row("PAUL", "Groceries", "Bakery"), row("LIDL", "Groceries", ""), row("BIOCOOP", "Groceries", "Organic shop"),
        row("ZARA", "Shopping", "Clothes"), row("DR HOUSE", "Health", "Doctor"), row("MGEN", "Health", "Health insurance"),
        row("LIVRET", "Transfers", "To my savings"), row("LDDS", "Transfers", "To my savings"),
        row("REFUSED", "Investments", "Crypto"), row("VET", "Pets", "Vet"), row("NONE", "", ""),
    }));
    QVERIFY(db.addCategoryRule(QStringLiteral("PAUL"), QStringLiteral("Groceries"), QStringLiteral("Bakery")) >= 0);
    QVERIFY(db.addCategoryRule(QStringLiteral("VET"), QStringLiteral("Pets"), QStringLiteral("Vet")) >= 0);
    int refused = -1;
    for (const Data::Transaction& t : db.transactionsForAccount(account)) {
        if (t.name == QLatin1String("REFUSED")) { refused = t.id; }
    }
    QVERIFY(db.setInternalTransfer(refused, false));

    // The preview changes nothing.
    const Database::CategoryUpgradePlan plan = db.categoryUpgradePlan();
    QVERIFY(plan.available);
    QCOMPARE(plan.undecidedTransfers, 2); // not the one that the user refused
    QCOMPARE(plan.moves.first().transactions, 2);
    QCOMPARE(plan.moves.first().to, (Data::CategoryPair{QStringLiteral("Savings and investments"), QStringLiteral("Savings")}));
    QCOMPARE(db.loadCategories().size(), qsizetype(4));

    CategoryController controller;
    const QVariantMap preview = controller.upgradePreview();
    QCOMPARE(preview.value(QStringLiteral("transactions")).toInt(), 8); // all but MGEN, VET and NONE
    QCOMPARE(preview.value(QStringLiteral("ownCategories")).toStringList(), QStringList{QStringLiteral("Pets")});
    QVERIFY(controller.upgradeToNewDefaults(true));

    const auto rows = categoriesByName(account);
    const auto pair = [](const char* category, const char* subcategory) {
        return qMakePair(QString::fromLatin1(category), QString::fromLatin1(subcategory));
    };
    QCOMPARE(rows.value(QStringLiteral("PAUL")), pair("Shopping", "Supermarket"));
    QCOMPARE(rows.value(QStringLiteral("LIDL")), pair("Shopping", "Supermarket"));
    QCOMPARE(rows.value(QStringLiteral("BIOCOOP")), pair("Shopping", "Organic shop"));
    QCOMPARE(rows.value(QStringLiteral("ZARA")), pair("Shopping", "Clothes and beauty"));
    QCOMPARE(rows.value(QStringLiteral("DR HOUSE")), pair("Health", "Care"));
    QCOMPARE(rows.value(QStringLiteral("MGEN")), pair("Health", "Health insurance"));
    QCOMPARE(rows.value(QStringLiteral("LIVRET")), pair("Savings and investments", "Savings"));
    QCOMPARE(rows.value(QStringLiteral("REFUSED")), pair("Savings and investments", "Investments"));
    QCOMPARE(rows.value(QStringLiteral("VET")), pair("Pets", "Vet"));
    QCOMPARE(rows.value(QStringLiteral("NONE")), pair("", ""));
    for (const Data::Transaction& t : db.transactionsForAccount(account)) {
        const bool savings = t.subcategory == QLatin1String("Savings");
        QCOMPARE(t.transferId, savings ? t.id : (t.id == refused ? Data::kNotATransfer : 0));
    }
    for (const Data::CategoryRule& rule : db.loadCategoryRules()) {
        QCOMPARE(qMakePair(rule.category, rule.subcategory),
                 rule.pattern == QLatin1String("PAUL") ? pair("Shopping", "Supermarket") : pair("Pets", "Vet"));
    }

    // The list: the new defaults, then the category of the user. Every pair
    // that a transaction uses is in it.
    const QVector<Data::Category> categories = db.loadCategories();
    QCOMPARE(categories.size(), Data::defaultCategories().size() + 1);
    QCOMPARE(categories.last().name, QStringLiteral("Pets"));
    for (const auto& used : rows) {
        const auto category = std::find_if(categories.cbegin(), categories.cend(),
                                           [&used](const Data::Category& c) { return c.name == used.first; });
        QVERIFY2(used.first.isEmpty() || (category != categories.cend()
                 && std::any_of(category->subcategories.cbegin(), category->subcategories.cend(),
                                [&used](const Data::Subcategory& s) { return s.name == used.second; })),
                 qPrintable(used.first + used.second));
        if (used.first == QLatin1String("Health")) {
            QCOMPARE(category->color, QStringLiteral("#010203")); // the colour of the user
        }
    }
    // Once is enough.
    QVERIFY(!db.categoryUpgradePlan().available);
    QVERIFY(db.categoryUpgradePlan().moves.isEmpty());

    // An operation saved by an import with a linked subcategory is a transfer.
    QVERIFY(db.saveImport(account, {row("VIR PEA", "Savings and investments", "Investments"), row("LIDL 2", "Shopping", "Supermarket")},
                          QString(), {}));
    for (const Data::Transaction& t : db.transactionsForAccount(account)) {
        if (t.name == QLatin1String("VIR PEA")) { QCOMPARE(t.transferId, t.id); }
        if (t.name == QLatin1String("LIDL 2")) { QCOMPARE(t.transferId, 0); }
    }
    // The link of a subcategory can go.
    const int index = static_cast<int>(controller.categories().size()) - 5; // Savings and investments
    QCOMPARE(controller.categories().at(index).toMap().value(QStringLiteral("name")).toString(),
             QStringLiteral("Savings and investments"));
    QVERIFY(controller.isTransferSubcategory(QStringLiteral("Savings and investments"), QStringLiteral("Savings")));
    controller.setSubcategoryTransfer(index, 0, false);
    controller.reload();
    QVERIFY(!controller.isTransferSubcategory(QStringLiteral("Savings and investments"), QStringLiteral("Savings")));
}

void DbWriteTest::categoryUpgradeKnowsTheNamesOfTheLanguage()
{
    using Data::CategoryPair;
    using Data::upgradedCategory;
    const auto pair = [](const char* category, const char* subcategory) {
        return CategoryPair{QString::fromLatin1(category), QString::fromLatin1(subcategory)};
    };
    FakeFrench french;
    QVERIFY(QCoreApplication::installTranslator(&french));
    const auto cleanup = qScopeGuard([&french]() { QCoreApplication::removeTranslator(&french); });
    // A database made in French, and one made in English and used in French.
    QCOMPARE(upgradedCategory(pair("fr:Groceries", "fr:Bakery")), pair("fr:Shopping", "fr:Supermarket"));
    QCOMPARE(upgradedCategory(pair("Groceries", "Bakery")), pair("fr:Shopping", "fr:Supermarket"));
    QCOMPARE(upgradedCategory(pair("Housing", "Rent")), pair("fr:Housing", "fr:Rent"));
    QCOMPARE(upgradedCategory(pair("Pets", "Vet")), pair("Pets", "Vet"));
    // A new default is never an old one: the upgrade changes nothing twice.
    for (const Data::DefaultCategory& category : Data::defaultCategories()) {
        QCOMPARE(upgradedCategory({category.name, QString()}), (CategoryPair{category.name, QString()}));
        QVERIFY(!Data::isOldDefault({category.name, QString()}));
        for (const Data::DefaultSubcategory& sub : category.subcategories) {
            QCOMPARE(upgradedCategory({category.name, sub.name}), (CategoryPair{category.name, sub.name}));
            QVERIFY2(!Data::isOldDefault({category.name, sub.name}), qPrintable(sub.name));
        }
    }
}

void DbWriteTest::accountTypeAndCategoryResetsClearTheOthers()
{
    // The account type and account category resets of Database management
    // (#239): an account keeps a type (or category) that is in the new list,
    // the others get none; the accounts and the transactions stay.
    Database& db = Database::instance();
    QVERIFY(db.addAccountType(QStringLiteral("CCP")) >= 0);
    QVERIFY(db.addAccountType(QStringLiteral("Bank X")) >= 0);
    QVERIFY(db.addAccountCategory(QStringLiteral("Savings"), QStringLiteral("#a6e3a1")) >= 0);
    QVERIFY(db.addAccountCategory(QStringLiteral("My own"), QStringLiteral("#89b4fa")) >= 0);
    const int checking = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QStringLiteral("My own"),
                                       QStringLiteral("EUR"), QStringLiteral(""));
    QVERIFY(db.addAccount(QStringLiteral("Joint"), QStringLiteral("Bank X"), QStringLiteral("Savings"),
                          QStringLiteral("EUR"), QStringLiteral("")) >= 0);
    QVERIFY(db.addAccount(QStringLiteral("Other bank"), QStringLiteral("Bank X"), QStringLiteral(""),
                          QStringLiteral("EUR"), QStringLiteral("")) >= 0);
    QVERIFY(db.insertTransactions(checking, {
        transaction(QStringLiteral("CARREFOUR"), QStringLiteral(""), QStringLiteral("")),
    }));
    const auto byName = [&db]() {
        QHash<QString, std::pair<QString, QString>> out;
        for (const Data::Account& account : db.loadAccounts()) {
            out.insert(account.name, {account.type, account.category});
        }
        return out;
    };

    // The types to the defaults (the test runs in English): CCP is there,
    // "Bank X" is not; its two accounts lose their type.
    int cleared = -1;
    QVERIFY2(db.replaceAccountTypes(Data::defaultAccountTypes(), cleared), qPrintable(db.lastError()));
    QCOMPARE(cleared, 2);
    QCOMPARE(db.loadAccountTypes().size(), Data::defaultAccountTypes().size());
    auto accounts = byName();
    QCOMPARE(accounts.size(), qsizetype(3));
    QCOMPARE(accounts.value(QStringLiteral("Checking")).first, QStringLiteral("CCP"));
    QCOMPARE(accounts.value(QStringLiteral("Joint")).first, QString());
    QCOMPARE(accounts.value(QStringLiteral("Other bank")).first, QString());

    // The categories to the defaults: Savings is there, "My own" is not.
    QVERIFY2(db.replaceAccountCategories(Data::defaultAccountCategories(), cleared), qPrintable(db.lastError()));
    QCOMPARE(cleared, 1);
    const QVector<Data::AccountCategory> categories = db.loadAccountCategories();
    QCOMPARE(categories.size(), Data::defaultAccountCategories().size());
    QCOMPARE(categories.first().name, Data::defaultAccountCategories().first().name);
    QCOMPARE(categories.first().color, Data::defaultAccountCategories().first().color);
    accounts = byName();
    QCOMPARE(accounts.value(QStringLiteral("Checking")).second, QString());
    QCOMPARE(accounts.value(QStringLiteral("Joint")).second, QStringLiteral("Savings"));

    // Remove all, from the controller: no type, no category; the accounts and
    // the transaction stay.
    DatabaseManagementController controller;
    QSignalSpy reset(&controller, &DatabaseManagementController::databaseReset);
    controller.resetAccountTypes();
    QCOMPARE(reset.count(), 1);
    QVERIFY2(controller.statusText().contains(QStringLiteral("1 account(s)")), qPrintable(controller.statusText()));
    controller.resetAccountCategories();
    QCOMPARE(reset.count(), 2);
    QVERIFY(db.loadAccountTypes().isEmpty());
    QVERIFY(db.loadAccountCategories().isEmpty());
    accounts = byName();
    QCOMPARE(accounts.size(), qsizetype(3));
    for (const auto& pair : std::as_const(accounts)) {
        QCOMPARE(pair, std::make_pair(QString(), QString()));
    }
    QCOMPARE(db.transactionsForAccount(checking).size(), qsizetype(1));

    // And back to the defaults from the controller: nothing to clear.
    controller.resetAccountTypesToDefaults();
    controller.resetAccountCategoriesToDefaults();
    QCOMPARE(reset.count(), 4);
    QVERIFY2(!controller.statusText().contains(QStringLiteral("account(s)")), qPrintable(controller.statusText()));
    QCOMPARE(db.loadAccountTypes().size(), Data::defaultAccountTypes().size());
    QCOMPARE(db.loadAccountCategories().size(), Data::defaultAccountCategories().size());
}

void DbWriteTest::investmentAssetsAreSavedAndChecked()
{
    Database& db = Database::instance();
    const int pea = db.addAccount(QStringLiteral("PEA"), QStringLiteral("PEA"), QString(), QStringLiteral("EUR"), QString(),
                                  Data::AccountKind::Investment);
    QVERIFY2(pea >= 0, qPrintable(db.lastError()));

    Data::AssetOperation buy;
    buy.kind = Data::AssetOperationKind::Buy;
    buy.date = QDate(2026, 1, 15);
    buy.quantity = 2.123456789; // the 9th decimal is rounded
    buy.unitPrice = 99.1234567;  // the 7th decimal is rounded
    buy.fees = 1.005;
    // The values that are refused before any write.
    QCOMPARE(db.addInvestmentAsset(pea, QStringLiteral("  "), buy), -1);
    Data::AssetOperation bad = buy;
    bad.quantity = 0;
    QCOMPARE(db.addInvestmentAsset(pea, QStringLiteral("ETF"), bad), -1);
    bad = buy;
    bad.unitPrice = -1;
    QCOMPARE(db.addInvestmentAsset(pea, QStringLiteral("ETF"), bad), -1);
    bad = buy;
    bad.date = QDate();
    QCOMPARE(db.addInvestmentAsset(pea, QStringLiteral("ETF"), bad), -1);
    QVERIFY(db.loadInvestmentAssets(pea).isEmpty());

    const int etf = db.addInvestmentAsset(pea, QStringLiteral(" ETF World "), buy);
    QVERIFY2(etf > 0, qPrintable(db.lastError()));
    QVector<Data::InvestmentAsset> assets = db.loadInvestmentAssets(pea);
    QCOMPARE(assets.size(), qsizetype(1));
    QCOMPARE(assets.first().name, QStringLiteral("ETF World"));
    QCOMPARE(assets.first().operations.size(), qsizetype(1));
    QCOMPARE(assets.first().operations.first().quantity, 2.12345679);
    QCOMPARE(assets.first().operations.first().unitPrice, 99.123457);

    // A sell of more units than the asset has on its date is refused.
    Data::AssetOperation sell;
    sell.assetId = etf;
    sell.kind = Data::AssetOperationKind::Sell;
    sell.date = QDate(2026, 1, 10); // before the buy
    sell.quantity = 1;
    sell.unitPrice = 100;
    QCOMPARE(db.addAssetTrade(sell), -1);
    sell.date = QDate(2026, 2, 1);
    sell.quantity = 3;
    QCOMPARE(db.addAssetTrade(sell), -1);
    sell.quantity = 2;
    const int sellId = db.addAssetTrade(sell);
    QVERIFY2(sellId > 0, qPrintable(db.lastError()));

    // The buy cannot go while the sell needs it.
    const int buyId = db.loadInvestmentAssets(pea).first().operations.first().id;
    QVERIFY(!db.removeAssetOperation(buyId));

    // A change of an operation: the same checks as a new one.
    Data::AssetOperation edited = sell;
    edited.id = sellId;
    edited.quantity = 3; // more than the asset has
    QVERIFY(!db.updateAssetOperation(edited));
    edited.quantity = 1.5;
    edited.fees = 2.5;
    edited.date = QDate(2026, 2, 3);
    QVERIFY2(db.updateAssetOperation(edited), qPrintable(db.lastError()));
    Data::AssetOperation reread = db.loadInvestmentAssets(pea).first().operations.last();
    QCOMPARE(reread.id, sellId);
    QCOMPARE(reread.quantity, 1.5);
    QCOMPARE(reread.fees, 2.5);
    QCOMPARE(reread.date, QDate(2026, 2, 3));
    edited.kind = Data::AssetOperationKind::Price; // a trade stays a trade
    QVERIFY(!db.updateAssetOperation(edited));
    // The buy cannot move after the sell.
    Data::AssetOperation movedBuy = db.loadInvestmentAssets(pea).first().operations.first();
    movedBuy.date = QDate(2026, 3, 1);
    QVERIFY(!db.updateAssetOperation(movedBuy));
    QVERIFY2(db.removeAssetOperation(sellId), qPrintable(db.lastError()));
    QVERIFY2(db.removeAssetOperation(buyId), qPrintable(db.lastError()));

    // One price a day: a second price of the same date replaces the first.
    QHash<int, double> prices{{etf, 101.0}};
    QVERIFY2(db.setAssetPrices(QDate(2026, 3, 1), prices), qPrintable(db.lastError()));
    prices[etf] = 102.0;
    QVERIFY2(db.setAssetPrices(QDate(2026, 3, 1), prices), qPrintable(db.lastError()));
    assets = db.loadInvestmentAssets(pea);
    QCOMPARE(assets.first().operations.size(), qsizetype(1));
    QCOMPARE(assets.first().operations.first().unitPrice, 102.0);
    QVERIFY(!db.setAssetPrices(QDate(2026, 3, 2), {{etf + 100, 1.0}})); // no such asset

    // The online prices: replaced as a whole, for the code of the link only.
    const QString code = QStringLiteral("CW8.PA");
    QVERIFY(!db.setAssetOnlinePrices(etf, code, {{QDate(2026, 3, 1), 1.0}})); // no link
    QVERIFY(db.setInvestmentAssetMarketLink(etf, {code, QStringLiteral("Amundi"), QStringLiteral("EUR")}));
    QVERIFY(db.setAssetOnlinePrices(etf, code, {{QDate(2026, 3, 1), 1.0}, {QDate(2026, 3, 2), 2.0}}));
    const QVector<Data::DatedPrice> online = {{QDate(2026, 3, 2), 3.0}};
    QVERIFY2(db.setAssetOnlinePrices(etf, code, online), qPrintable(db.lastError()));
    QVERIFY(!db.setAssetOnlinePrices(etf, code, {{QDate(2026, 3, 3), -1.0}}));
    QCOMPARE(db.loadInvestmentAssets(pea).first().onlinePrices, online);

    // The account takes its assets with it.
    QVERIFY2(db.removeAccount(pea), qPrintable(db.lastError()));
    QSqlQuery query(db.sqlDatabase());
    QVERIFY(query.exec(QStringLiteral("SELECT (SELECT COUNT(*) FROM investment_assets)"
                                      " + (SELECT COUNT(*) FROM asset_operations)"
                                      " + (SELECT COUNT(*) FROM asset_online_prices);")));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 0);
}

void DbWriteTest::investmentsPageWorksOnTheAssets()
{
    Database& db = Database::instance();
    QVERIFY(db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QString(), QStringLiteral("EUR"), QString()) >= 0);
    const int pea = db.addAccount(QStringLiteral("My PEA"), QStringLiteral("PEA"), QString(), QStringLiteral("EUR"), QString(),
                                  Data::AccountKind::Investment);
    QVERIFY(pea >= 0);
    // A valuation from before: the assets replace it in the value.
    QVERIFY(db.addBalanceCheckpoint(pea, QDate(2025, 12, 31), 5000.0, QString()) >= 0);

    InvestmentsController controller;
    QCOMPARE(controller.accountNames(), QStringList{QStringLiteral("My PEA")});
    QCOMPARE(controller.currentIndex(), 0);
    QVERIFY(!controller.hasAssets());

    const QString today = controller.todayIso();
    const QString earlier = QDate::currentDate().addMonths(-2).toString(Qt::ISODate);
    QVERIFY2(controller.addAsset(QStringLiteral("ETF World"), earlier, QStringLiteral("2,5"),
                                 QStringLiteral("100"), QStringLiteral("1"), QStringLiteral("ETF")),
             qPrintable(controller.error()));
    QVERIFY(controller.hasAssets());
    QCOMPARE(controller.assets().first().toMap().value(QStringLiteral("category")).toString(), QStringLiteral("ETF"));
    // The same name in another case is refused.
    QVERIFY(!controller.addAsset(QStringLiteral("etf world"), today, QStringLiteral("1"), QStringLiteral("1"), QString(),
                                 QString()));
    QVERIFY(controller.error().startsWith(QStringLiteral("Could not add the asset")));
    // A sell of more units than held.
    QVERIFY(!controller.addTrade(0, true, today, QStringLiteral("3"), QStringLiteral("110"), QString()));
    QVERIFY(!controller.error().isEmpty());
    QVERIFY2(controller.addTrade(0, true, today, QStringLiteral("1"), QStringLiteral("110"), QString()),
             qPrintable(controller.error()));

    // The price form: 1.5 units at 120 is 180, and 150 is 100 a unit.
    const QVariantList rows = controller.priceRows();
    QCOMPARE(rows.size(), qsizetype(1));
    double number = 0;
    QVERIFY(InvestmentsController::parseNumber(controller.valueForPrice(0, QStringLiteral("120")), number));
    QCOMPARE(number, 180.0);
    QVERIFY(InvestmentsController::parseNumber(controller.priceForValue(0, QStringLiteral("150")), number));
    QCOMPARE(number, 100.0);
    QVERIFY(controller.valueForPrice(0, QStringLiteral("abc")).isEmpty());
    QVERIFY(!controller.setPrices(today, {QVariantMap{{"assetIndex", 0}, {"price", QString()}}}));
    QVERIFY2(controller.setPrices(today, {QVariantMap{{"assetIndex", 0}, {"price", QStringLiteral("120")}}}),
             qPrintable(controller.error()));

    // KPIs: value 180, invested 251 - 110 = 141, gain 39.
    const QVariantList kpis = controller.kpis();
    QCOMPARE(kpis.at(0).toMap().value(QStringLiteral("value")).toString(), Fmt::money(180.0, Fmt::Currency::EUR));
    QCOMPARE(kpis.at(1).toMap().value(QStringLiteral("value")).toString(), Fmt::money(141.0, Fmt::Currency::EUR));
    QCOMPARE(kpis.at(2).toMap().value(QStringLiteral("value")).toString(), Fmt::money(39.0, Fmt::Currency::EUR, true));
    QCOMPARE(controller.allocation().size(), qsizetype(1));
    QCOMPARE(controller.operations(0).size(), qsizetype(3)); // buy, sell, price
    QCOMPARE(controller.portfolioValues().last().toDouble(), 180.0);
    QCOMPARE(controller.investedValues().last().toDouble(), 141.0);

    // The net worth takes the value of the assets, not the old valuation.
    qint64 peaValue = -1;
    for (const NetWorthScope::ScopeAccount& account : NetWorthScope::load()) {
        if (account.account.id == pea) {
            peaValue = NetWorthCalc::valueCentsAt(account.history, QDate::currentDate());
        }
    }
    QCOMPARE(peaValue, qint64(18000));

    // Numbers as the user types them.
    QVERIFY(InvestmentsController::parseNumber(QStringLiteral("1 234,5"), number));
    QCOMPARE(number, 1234.5);
    QVERIFY(InvestmentsController::parseNumber(QStringLiteral("0.00012345"), number));
    QCOMPARE(number, 0.00012345);
    QVERIFY(!InvestmentsController::parseNumber(QStringLiteral("12a"), number));

    QVERIFY2(controller.renameAsset(0, QStringLiteral("MSCI World")), qPrintable(controller.error()));
    QCOMPARE(controller.assets().first().toMap().value(QStringLiteral("name")).toString(), QStringLiteral("MSCI World"));
    QVERIFY2(controller.removeAsset(0), qPrintable(controller.error()));
    QVERIFY(!controller.hasAssets());
}

void DbWriteTest::assetPageShowsOneLine()
{
    Database& db = Database::instance();
    const int pea = db.addAccount(QStringLiteral("PEA"), QStringLiteral("PEA"), QString(), QStringLiteral("EUR"), QString(),
                                  Data::AccountKind::Investment);
    const int cto = db.addAccount(QStringLiteral("CTO"), QStringLiteral("CTO"), QString(), QStringLiteral("EUR"), QString(),
                                  Data::AccountKind::Investment);
    QVERIFY(pea >= 0 && cto >= 0);
    const QDate today = QDate::currentDate();
    // World: 10 units at 100 + 2 of fees, a sell of 4 at 120, a price of 150.
    const int world = db.addInvestmentAsset(pea, QStringLiteral("World"),
                                            {0, 0, today.addMonths(-6), Data::AssetOperationKind::Buy, 10, 100.0, 2.0},
                                            QStringLiteral("ETF"));
    QVERIFY(world >= 0);
    QVERIFY(db.addAssetTrade({0, world, today.addMonths(-2), Data::AssetOperationKind::Sell, 4, 120.0, 0}) >= 0);
    QVERIFY(db.setAssetPrices(today.addDays(-1), {{world, 150.0}}));
    // Two more lines: 300 in the PEA, 600 in the CTO (an ETF too).
    QVERIFY(db.addInvestmentAsset(pea, QStringLiteral("Bond"), {0, 0, today.addMonths(-3), Data::AssetOperationKind::Buy, 3, 100.0, 0}) >= 0);
    QVERIFY(db.addInvestmentAsset(cto, QStringLiteral("S&P"), {0, 0, today.addMonths(-3), Data::AssetOperationKind::Buy, 6, 100.0, 0},
                                  QStringLiteral("ETF")) >= 0);

    AssetDetailController detail;
    QVERIFY(!detail.exists());
    detail.setAssetId(world);
    QVERIFY(detail.exists());
    QCOMPARE(detail.name(), QStringLiteral("World"));
    QCOMPARE(detail.accountName(), QStringLiteral("PEA"));
    QCOMPARE(detail.accountId(), pea);
    QCOMPARE(detail.category(), QStringLiteral("ETF"));
    QVERIFY(!detail.stalePrice());

    // Value 6 × 150 = 900. A unit cost 100.2 (fees in), so the 6 units 601.2.
    // Realized: 4 × 120 - 4 × 100.2 = 79.2.
    const QVariantList kpis = detail.kpis();
    QCOMPARE(kpis.size(), qsizetype(5));
    QCOMPARE(kpis.at(0).toMap().value(QStringLiteral("value")).toString(), Fmt::money(900.0, Fmt::Currency::EUR));
    QCOMPARE(kpis.at(1).toMap().value(QStringLiteral("value")).toString(), Fmt::money(298.8, Fmt::Currency::EUR, true));
    QCOMPARE(kpis.at(3).toMap().value(QStringLiteral("value")).toString(), Fmt::money(79.2, Fmt::Currency::EUR, true));

    // Weights: 900 of 1200 in the PEA, 900 of 1500 ETF, 900 of 1800 in all.
    const QVariantList weights = detail.weights();
    QCOMPARE(weights.size(), qsizetype(3));
    QCOMPARE(weights.at(0).toMap().value(QStringLiteral("share")).toDouble(), 0.75);
    QCOMPARE(weights.at(1).toMap().value(QStringLiteral("share")).toDouble(), 0.6);
    QCOMPARE(weights.at(2).toMap().value(QStringLiteral("share")).toDouble(), 0.5);
    QVERIFY(!detail.weightNote().isEmpty()); // the biggest line

    // The chart: the last point is today; one buy and one sell on it.
    QCOMPARE(detail.values().last().toDouble(), 900.0);
    QCOMPARE(detail.investedValues().last().toDouble(), 1002.0 - 480.0);
    QCOMPARE(detail.trades().size(), qsizetype(2));
    QVERIFY(detail.trades().at(1).toMap().value(QStringLiteral("sell")).toBool());
    // The unit price mode: the price of a unit, the cost of a unit held (fees
    // in), the price of each trade, and an axis from 100 to 150 with a tenth of
    // the range above and below.
    QCOMPARE(detail.unitPrices().last().toDouble(), 150.0);
    QVERIFY(qFuzzyCompare(detail.averageCosts().last().toDouble(), 100.2));
    QCOMPARE(detail.trades().at(1).toMap().value(QStringLiteral("price")).toDouble(), 120.0);
    QVERIFY(qFuzzyCompare(detail.priceMin(), 95.0));
    QVERIFY(qFuzzyCompare(detail.priceMax(), 155.0));

    // The operations (trades only, newest first), and the prices.
    QCOMPARE(detail.operations().size(), qsizetype(2));
    QCOMPARE(detail.operations().first().toMap().value(QStringLiteral("kind")).toString(), QStringLiteral("sell"));
    QCOMPARE(detail.prices().size(), qsizetype(1));
    QVERIFY(!detail.prices().first().toMap().value(QStringLiteral("online")).toBool());
    QCOMPARE(detail.summary().size(), qsizetype(5));

    // Since the first buy, the price went from 100 to 150.
    const QVariantMap sinceBuy = detail.pricePerformance().last().toMap();
    QCOMPARE(sinceBuy.value(QStringLiteral("tone")).toInt(), 1);
    QVERIFY(sinceBuy.value(QStringLiteral("text")).toString().startsWith(QStringLiteral("+50")));

    // A line that does not exist.
    detail.setAssetId(world + 100);
    QVERIFY(!detail.exists());
    QVERIFY(detail.kpis().isEmpty());

    // InvestmentsController finds the account and the line of the page.
    InvestmentsController controller;
    QCOMPARE(controller.indexOfAccount(cto), 1);
    QCOMPARE(controller.indexOfAccount(-5), -1);
    controller.setCurrentIndex(controller.indexOfAccount(pea));
    QCOMPARE(controller.currentAccountId(), pea);
    QCOMPARE(controller.indexOfAsset(world), 0);
    QCOMPARE(controller.indexOfAsset(world + 100), -1);
}

void DbWriteTest::historyTabChangesAnOperation()
{
    Database& db = Database::instance();
    const int pea = db.addAccount(QStringLiteral("PEA"), QStringLiteral("PEA"), QString(), QStringLiteral("EUR"), QString(),
                                  Data::AccountKind::Investment);
    const QDate today = QDate::currentDate();
    const int world = db.addInvestmentAsset(pea, QStringLiteral("World"),
                                            {0, 0, today.addMonths(-3), Data::AssetOperationKind::Buy, 10, 100.0, 0});
    QVERIFY(db.addAssetTrade({0, world, today.addMonths(-1), Data::AssetOperationKind::Sell, 4, 120.0, 0}) >= 0);
    QVERIFY(db.setAssetPrices(today, {{world, 130.0}}));

    InvestmentsController controller;
    QVariantList rows = controller.accountOperations();
    QCOMPARE(rows.size(), qsizetype(3));
    // Newest first: the price, the sell, the buy.
    QCOMPARE(rows.at(0).toMap().value(QStringLiteral("kind")).toString(), QStringLiteral("price"));
    QCOMPARE(rows.at(1).toMap().value(QStringLiteral("kind")).toString(), QStringLiteral("sell"));
    const QVariantMap buy = rows.at(2).toMap();
    QCOMPARE(buy.value(QStringLiteral("assetId")).toInt(), world);
    QCOMPARE(buy.value(QStringLiteral("assetName")).toString(), QStringLiteral("World"));
    // The money of each operation, for the chart: a price update has none.
    QCOMPARE(rows.at(0).toMap().value(QStringLiteral("amount")).toDouble(), 0.0);
    QCOMPARE(rows.at(1).toMap().value(QStringLiteral("amount")).toDouble(), 480.0);
    QCOMPARE(buy.value(QStringLiteral("amount")).toDouble(), -1000.0);

    // A buy of 3 units cannot carry a sell of 4.
    const int buyId = buy.value(QStringLiteral("id")).toInt();
    QVERIFY(!controller.updateOperation(buyId, QStringLiteral("buy"), buy.value(QStringLiteral("dateIso")).toString(),
                                        QStringLiteral("3"), QStringLiteral("100"), QString()));
    QVERIFY(!controller.error().isEmpty());
    QVERIFY2(controller.updateOperation(buyId, QStringLiteral("buy"), buy.value(QStringLiteral("dateIso")).toString(),
                                        QStringLiteral("12"), QStringLiteral("95,5"), QStringLiteral("1")),
             qPrintable(controller.error()));
    rows = controller.accountOperations();
    QCOMPARE(rows.at(2).toMap().value(QStringLiteral("unitsField")).toString(), QStringLiteral("12"));
    QCOMPARE(rows.at(2).toMap().value(QStringLiteral("feesField")).toString(), QLocale().toString(1));
    // A price: its date and its price.
    const QVariantMap price = rows.at(0).toMap();
    QVERIFY2(controller.updateOperation(price.value(QStringLiteral("id")).toInt(), QStringLiteral("price"),
                                        today.addDays(-1).toString(Qt::ISODate), QString(), QStringLiteral("128"), QString()),
             qPrintable(controller.error()));
    QCOMPARE(controller.accountOperations().at(0).toMap().value(QStringLiteral("dateIso")).toString(),
             today.addDays(-1).toString(Qt::ISODate));
    QVERIFY(!controller.updateOperation(buyId, QStringLiteral("buy"), QStringLiteral("not a date"), QStringLiteral("12"),
                                        QStringLiteral("95"), QString()));
}

void DbWriteTest::assetHistoryTextIsParsed()
{
    using namespace AssetHistoryImport;
    // Numbers and dates of the files of the brokers.
    double number = 0;
    QVERIFY(parseNumber(QStringLiteral("1.234,56"), number));
    QCOMPARE(number, 1234.56);
    QVERIFY(parseNumber(QStringLiteral("1,234.56"), number));
    QCOMPARE(number, 1234.56);
    QVERIFY(parseNumber(QStringLiteral("12,50 \u20AC"), number));
    QCOMPARE(number, 12.5);
    QVERIFY(parseNumber(QStringLiteral("1 000 EUR"), number));
    QCOMPARE(number, 1000.0);
    QVERIFY(!parseNumber(QStringLiteral("abc"), number));
    QCOMPARE(parseDate(QStringLiteral("2024-03-15")), QDate(2024, 3, 15));
    QCOMPARE(parseDate(QStringLiteral("15/03/2024")), QDate(2024, 3, 15));
    QCOMPARE(parseDate(QStringLiteral("15/03/24")), QDate(2024, 3, 15));
    QCOMPARE(parseDate(QStringLiteral("15.03.2024")), QDate(2024, 3, 15));
    QCOMPARE(parseDate(QStringLiteral("2024-03-15T10:00:00")), QDate(2024, 3, 15));
    QVERIFY(!parseDate(QStringLiteral("hier")).isValid());

    // No header: the default order, separator ";".
    Parsed parsed = parse(QStringLiteral("15/03/2024;ETF World;Achat;2,5;100;1\n"
                                         "\n"
                                         "16/03/2024;ETF World;vente;-1;110\n"
                                         "17/03/2024;ETF World;cours;;120\n"
                                         "18/03/2024;ETF World;don;1;1\n"));
    QVERIFY2(parsed.error.isEmpty(), qPrintable(parsed.error));
    QVERIFY(!parsed.hasHeader);
    QCOMPARE(parsed.rows.size(), qsizetype(4));
    QCOMPARE(parsed.rows.at(0).kind, Data::AssetOperationKind::Buy);
    QCOMPARE(parsed.rows.at(0).quantity, 2.5);
    QCOMPARE(parsed.rows.at(0).fees, 1.0);
    QCOMPARE(parsed.rows.at(1).kind, Data::AssetOperationKind::Sell);
    QCOMPARE(parsed.rows.at(1).quantity, 1.0); // a negative sell is read as positive
    QCOMPARE(parsed.rows.at(1).line, 3);
    QCOMPARE(parsed.rows.at(2).kind, Data::AssetOperationKind::Price);
    QCOMPARE(parsed.rows.at(2).unitPrice, 120.0);
    QVERIFY(parsed.rows.at(2).error.isEmpty());
    QVERIFY(!parsed.rows.at(3).error.isEmpty()); // "don" is not an operation

    // A header in another order, with a tab (rows pasted from a spreadsheet)
    // and a column that is not read.
    parsed = parse(QStringLiteral("Op\u00E9ration\tQuantit\u00E9\tNom\tDate\tPrix unitaire (\u20AC)\tFrais\tCommentaire\tCat\u00E9gorie\n"
                                  "Achat\t3\tAir Liquide\t2023-05-02\t150,20\t2,5\tx\tStocks\n"));
    QVERIFY2(parsed.error.isEmpty(), qPrintable(parsed.error));
    QVERIFY(parsed.hasHeader);
    QCOMPARE(parsed.rows.size(), qsizetype(1));
    QCOMPARE(parsed.rows.at(0).assetName, QStringLiteral("Air Liquide"));
    QCOMPARE(parsed.rows.at(0).date, QDate(2023, 5, 2));
    QCOMPARE(parsed.rows.at(0).unitPrice, 150.2);
    QCOMPARE(parsed.rows.at(0).fees, 2.5);
    QCOMPARE(parsed.rows.at(0).category, QStringLiteral("Stocks"));
    QVERIFY(parsed.rows.at(0).error.isEmpty());

    // Commas and quotes.
    parsed = parse(QStringLiteral("2024-01-02,\"Fund A, B\",buy,1.5,\"1,000.50\",0\n"));
    QVERIFY2(parsed.error.isEmpty(), qPrintable(parsed.error));
    QCOMPARE(parsed.rows.at(0).assetName, QStringLiteral("Fund A, B"));
    QCOMPARE(parsed.rows.at(0).unitPrice, 1000.5);

    // A header with no date column; an empty text.
    QVERIFY(!parse(QStringLiteral("Nom;Op\u00E9ration;Prix\nX;achat;1\n")).error.isEmpty());
    QVERIFY(!parse(QStringLiteral("  \n\n")).error.isEmpty());

    // plan(): the new assets, the sells of too many units, the price twice
    // on the same date, and a new asset with no buy.
    parsed = parse(QStringLiteral("2024-01-02;A;achat;1;10\n"
                                  "2024-01-03;A;vente;2;10\n"
                                  "2024-01-04;A;cours;;11\n"
                                  "2024-01-04;A;cours;;12\n"
                                  "2024-01-05;B;cours;;5\n"));
    const Plan p = plan(parsed, {});
    QCOMPARE(p.newAssets, QStringList{QStringLiteral("A")});
    QCOMPARE(p.rows.at(0).status, Status::New);
    QVERIFY(p.rows.at(0).newAsset);
    QCOMPARE(p.rows.at(1).status, Status::Error);
    QCOMPARE(p.rows.at(2).status, Status::New);
    QCOMPARE(p.rows.at(3).status, Status::Error);
    QCOMPARE(p.rows.at(4).status, Status::Error);
    QCOMPARE(p.newCount, 2);
    QCOMPARE(p.errorCount, 3);
}

void DbWriteTest::assetHistoryIsImported()
{
    Database& db = Database::instance();
    const int checking = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QString(),
                                       QStringLiteral("EUR"), QString());
    const int pea = db.addAccount(QStringLiteral("My PEA"), QStringLiteral("PEA"), QString(), QStringLiteral("EUR"),
                                  QString(), Data::AccountKind::Investment);
    QVERIFY(checking >= 0 && pea >= 0);

    const QVector<Data::AssetCategory> categories = db.loadAssetCategories();
    if (std::none_of(categories.cbegin(), categories.cend(),
                     [](const Data::AssetCategory& c) { return c.name == QLatin1String("Stocks"); })) {
        QVERIFY(db.addAssetCategory(QStringLiteral("Stocks")) >= 0);
    }

    InvestmentsController controller;
    QVERIFY2(controller.addAsset(QStringLiteral("ETF World"), QStringLiteral("2024-01-10"), QStringLiteral("2"),
                                 QStringLiteral("100"), QString(), QString()),
             qPrintable(controller.error()));

    const QString history = QStringLiteral("Date;Actif;Op\u00E9ration;Quantit\u00E9;Prix;Frais;Cat\u00E9gorie\n"
                                           "10/01/2024;etf world;Achat;2;100;0\n" // already in the account
                                           "15/02/2024;ETF World;Achat;1;105;1\n"
                                           "01/03/2024;Air Liquide;Achat;3;150;2;stocks\n"
                                           "05/03/2024;ETF World;Vente;2;110;1\n"
                                           "31/03/2024;Air Liquide;Cours;;160\n");
    QVariantMap preview = controller.previewHistory(history);
    QVERIFY2(preview.value(QStringLiteral("error")).toString().isEmpty(),
             qPrintable(preview.value(QStringLiteral("error")).toString()));
    QCOMPARE(preview.value(QStringLiteral("newCount")).toInt(), 4);
    QCOMPARE(preview.value(QStringLiteral("duplicateCount")).toInt(), 1);
    QCOMPARE(preview.value(QStringLiteral("errorCount")).toInt(), 0);
    QCOMPARE(preview.value(QStringLiteral("newAssets")).toStringList(), QStringList{QStringLiteral("Air Liquide")});
    const QVariantList rows = preview.value(QStringLiteral("rows")).toList();
    QCOMPARE(rows.size(), qsizetype(5));
    QCOMPARE(rows.at(0).toMap().value(QStringLiteral("status")).toString(), QStringLiteral("duplicate"));
    QVERIFY(rows.at(2).toMap().value(QStringLiteral("newAsset")).toBool());

    QVERIFY2(controller.importHistory(history), qPrintable(controller.error()));
    QVERIFY(controller.importResult().contains(QStringLiteral("4")));
    const QVector<Data::InvestmentAsset> assets = db.loadInvestmentAssets(pea);
    QCOMPARE(assets.size(), qsizetype(2));
    QCOMPARE(assets.at(0).operations.size(), qsizetype(3)); // the first buy, a buy, a sell
    QCOMPARE(assets.at(1).name, QStringLiteral("Air Liquide"));
    // The category takes the name of the list ("Stocks", a default category).
    QCOMPARE(assets.at(1).category, QStringLiteral("Stocks"));
    QCOMPARE(assets.at(1).operations.size(), qsizetype(2));

    // A second import of the same text adds nothing.
    preview = controller.previewHistory(history);
    QCOMPARE(preview.value(QStringLiteral("newCount")).toInt(), 0);
    QCOMPARE(preview.value(QStringLiteral("duplicateCount")).toInt(), 5);
    QVERIFY(!controller.importHistory(history));
    QCOMPARE(db.loadInvestmentAssets(pea).at(0).operations.size(), qsizetype(3));

    // A text with an error is refused, and nothing is written.
    QVERIFY(!controller.importHistory(QStringLiteral("2024-04-01;ETF World;achat;1;100\n"
                                                     "2024-04-02;ETF World;vente;50;100\n")));
    QVERIFY(controller.error().startsWith(QStringLiteral("Could not import the history")));
    QCOMPARE(db.loadInvestmentAssets(pea).at(0).operations.size(), qsizetype(3));

    // The database checks again: a sell of too many units, a current
    // account, all or nothing.
    Database::ImportedAssetOperation sell;
    sell.assetName = QStringLiteral("ETF World");
    sell.operation.kind = Data::AssetOperationKind::Sell;
    sell.operation.date = QDate(2024, 4, 1);
    sell.operation.quantity = 10;
    sell.operation.unitPrice = 100;
    Database::ImportedAssetOperation buy = sell;
    buy.assetName = QStringLiteral("New fund");
    buy.operation.kind = Data::AssetOperationKind::Buy;
    QVERIFY(!db.importAssetOperations(pea, {buy, sell}));
    QCOMPARE(db.loadInvestmentAssets(pea).size(), qsizetype(2));
    QVERIFY(!db.importAssetOperations(checking, {buy}));
    int created = -1;
    QVERIFY2(db.importAssetOperations(pea, {buy}, &created), qPrintable(db.lastError()));
    QCOMPARE(created, 1);
    QCOMPARE(db.loadInvestmentAssets(pea).size(), qsizetype(3));
}

void DbWriteTest::accountKindIsSavedAndChecked()
{
    // The kind of an account (Data::AccountKind) is saved; a change that
    // would hide data of the old kind is refused; an investment account
    // gets no statement import.
    Database& db = Database::instance();
    const int checking = db.addAccount(QStringLiteral("Checking"), QStringLiteral("CCP"), QString(),
                                       QStringLiteral("EUR"), QString());
    const int pea = db.addAccount(QStringLiteral("Shares"), QStringLiteral("PEA"), QString(), QStringLiteral("EUR"),
                                  QString(), Data::AccountKind::Investment);
    QVERIFY(checking >= 0 && pea >= 0);
    QCOMPARE(db.accountKindOf(checking), Data::AccountKind::Current);
    QCOMPARE(db.accountKindOf(pea), Data::AccountKind::Investment);

    // Current → Savings → Current: no data stops it.
    QVERIFY(db.kindChangeBlocker(checking, Data::AccountKind::Savings).isEmpty());
    QVERIFY2(db.updateAccount(checking, QStringLiteral("Checking"), QStringLiteral("CCP"), QString(),
                              QStringLiteral("EUR"), QString(), Data::AccountKind::Savings),
             qPrintable(db.lastError()));
    QCOMPARE(db.accountKindOf(checking), Data::AccountKind::Savings);

    // An account with transactions does not become an investment account.
    QVERIFY(db.insertTransactions(checking, {transaction(QStringLiteral("CARREFOUR"), QString(), QString())}));
    QVERIFY(!db.kindChangeBlocker(checking, Data::AccountKind::Investment).isEmpty());
    QVERIFY(!db.updateAccount(checking, QStringLiteral("Checking"), QStringLiteral("CCP"), QString(),
                              QStringLiteral("EUR"), QString(), Data::AccountKind::Investment));
    QCOMPARE(db.accountKindOf(checking), Data::AccountKind::Savings);

    // An account with assets stays an investment account.
    Data::AssetOperation buy;
    buy.kind = Data::AssetOperationKind::Buy;
    buy.date = QDate(2026, 1, 15);
    buy.quantity = 1.0;
    buy.unitPrice = 100.0;
    QVERIFY(db.addInvestmentAsset(pea, QStringLiteral("ETF"), buy) > 0);
    QVERIFY(!db.kindChangeBlocker(pea, Data::AccountKind::Current).isEmpty());
    QVERIFY(db.kindChangeBlocker(pea, Data::AccountKind::Investment).isEmpty());

    // No statement import to an investment account.
    QVERIFY(!db.saveImport(pea, {transaction(QStringLiteral("GOOD"), QString(), QString())}, QString(), {}));
    QCOMPARE(db.transactionCountForAccount(pea), 0);

    // The controller: the kind in the list, an unknown kind refused, the
    // blocker for the form.
    AccountController controller;
    const int shares = indexOfName(controller.accounts(), QStringLiteral("Shares"));
    QCOMPARE(controller.accounts().at(shares).toMap().value(QStringLiteral("kind")).toString(),
             QStringLiteral("investment"));
    QVERIFY(controller.accounts().at(shares).toMap().value(QStringLiteral("isInvestment")).toBool());
    QVERIFY(!controller.kindChangeBlocker(shares, QStringLiteral("current")).isEmpty());
    controller.updateAccount(shares, QStringLiteral("Shares"), QStringLiteral("PEA"), QString(), QStringLiteral("EUR"),
                             QString(), QStringLiteral("current"));
    QCOMPARE(controller.statusLevel(), QStringLiteral("warning"));
    QCOMPARE(db.accountKindOf(pea), Data::AccountKind::Investment);
    const qsizetype before = controller.accounts().size();
    controller.addAccount(QStringLiteral("Loan"), QString(), QString(), QStringLiteral("EUR"), QString(),
                          QStringLiteral("loan"));
    QCOMPARE(controller.accounts().size(), before);
    controller.addAccount(QStringLiteral("Livret"), QString(), QString(), QStringLiteral("EUR"), QString(),
                          QStringLiteral("savings"));
    QCOMPARE(controller.accounts().size(), before + 1);
    QCOMPARE(controller.accounts().last().toMap().value(QStringLiteral("kind")).toString(), QStringLiteral("savings"));
}

void DbWriteTest::assetCategoriesAreSeededRenamedAndRemoved()
{
    // The default asset categories are written once (their own record); a
    // rename reaches the assets, a removal leaves them with no category. A
    // new file: the reset of init() records the defaults as written.
    Database& db = Database::instance();
    db.close();
    const auto reopen = qScopeGuard([this, &db]() {
        db.close();
        db.open(m_dir.filePath(QStringLiteral("test.db")));
    });
    QVERIFY2(db.open(m_dir.filePath(QStringLiteral("asset-categories.db"))), qPrintable(db.lastError()));
    QVERIFY(!db.defaultsWritten(Database::Defaults::AssetCategories));
    {
        AccountController controller;
        QCOMPARE(controller.assetCategories().size(), 4);
        QCOMPARE(controller.assetCategories().first().toMap().value(QStringLiteral("name")).toString(),
                 QStringLiteral("ETF"));
    }
    QVERIFY(db.defaultsWritten(Database::Defaults::AssetCategories));

    const int pea = db.addAccount(QStringLiteral("PEA"), QStringLiteral("PEA"), QString(), QStringLiteral("EUR"), QString(),
                                  Data::AccountKind::Investment);
    Data::AssetOperation buy;
    buy.kind = Data::AssetOperationKind::Buy;
    buy.date = QDate(2026, 1, 15);
    buy.quantity = 1.0;
    buy.unitPrice = 100.0;
    const int gold = db.addInvestmentAsset(pea, QStringLiteral("Gold"), buy, QStringLiteral("Metals"));
    const int etf = db.addInvestmentAsset(pea, QStringLiteral("World"), buy);
    QVERIFY(gold > 0 && etf > 0);
    QVERIFY(db.setInvestmentAssetCategory(etf, QStringLiteral("ETF")));
    const auto categoryOf = [&db, pea](int assetId) {
        for (const Data::InvestmentAsset& asset : db.loadInvestmentAssets(pea)) {
            if (asset.id == assetId) {
                return asset.category;
            }
        }
        return QStringLiteral("?");
    };
    QCOMPARE(categoryOf(gold), QStringLiteral("Metals"));
    QCOMPARE(categoryOf(etf), QStringLiteral("ETF"));

    AccountController controller;   // the record is there: no new defaults
    QCOMPARE(controller.assetCategories().size(), 4);
    const int metals = indexOfName(controller.assetCategories(), QStringLiteral("Metals"));
    controller.renameAssetCategory(metals, QStringLiteral("etf"));
    QCOMPARE(controller.statusLevel(), QStringLiteral("warning"));
    controller.renameAssetCategory(metals, QStringLiteral("Precious metals"));
    QCOMPARE(categoryOf(gold), QStringLiteral("Precious metals"));
    controller.removeAssetCategory(indexOfName(controller.assetCategories(), QStringLiteral("ETF")));
    QCOMPARE(controller.assetCategories().size(), 3);
    QCOMPARE(categoryOf(etf), QString());
    QCOMPARE(categoryOf(gold), QStringLiteral("Precious metals"));
    controller.addAssetCategory(QStringLiteral("bonds"));
    controller.addAssetCategory(QStringLiteral("Bonds")); // same name, another case: refused
    QCOMPARE(controller.assetCategories().size(), 4);
}

// The gains of a year: the units held at its start, the units bought during it,
// the lines sold out, and the filters (PositionsController).
void DbWriteTest::positionsGiveTheGainsOfAYear()
{
    Database& db = Database::instance();
    const int pea = db.addAccount(QStringLiteral("PEA"), QStringLiteral("PEA"), QString(), QStringLiteral("EUR"), QString(),
                                  Data::AccountKind::Investment);
    QVERIFY(pea >= 0);
    // The year before this one: its dates are in the past on every day.
    const int year = QDate::currentDate().year() - 1;
    // World: 10 units, 1 000 € at the start of the year, then 5 units at 104 €. 108 € at the end.
    const int world = db.addInvestmentAsset(pea, QStringLiteral("ETF MSCI World"),
                                            {0, 0, QDate(year - 1, 3, 3), Data::AssetOperationKind::Buy, 10, 80.0, 0},
                                            QStringLiteral("ETF"));
    QVERIFY(world >= 0);
    QVERIFY(db.setAssetPrices(QDate(year - 1, 12, 30), {{world, 100.0}}));
    QVERIFY(db.addAssetTrade({0, world, QDate(year, 6, 1), Data::AssetOperationKind::Buy, 5, 104.0, 0}) >= 0);
    QVERIFY(db.setAssetPrices(QDate(year, 12, 30), {{world, 108.0}}));
    // Gold: held at the start with an old price, then sold out.
    const int gold = db.addInvestmentAsset(pea, QStringLiteral("Gold"),
                                           {0, 0, QDate(year - 1, 3, 3), Data::AssetOperationKind::Buy, 1, 50.0, 0},
                                           QStringLiteral("Metals"));
    QVERIFY(db.addAssetTrade({0, gold, QDate(year, 7, 1), Data::AssetOperationKind::Sell, 1, 60.0, 0}) >= 0);

    PositionsController positions;
    QCOMPARE(positions.years().size(), qsizetype(3));
    QCOMPARE(positions.year(), year + 1);
    positions.setYear(year);
    QCOMPARE(positions.year(), year);
    positions.setYear(year - 5); // no operation yet
    QCOMPARE(positions.year(), year);

    QVERIFY(positions.yearHasSells());
    QVERIFY(positions.yearWarning().contains(QStringLiteral("Gold")));
    QVERIFY(!positions.yearWarning().contains(QStringLiteral("World")));
    const QVariantList rows = positions.yearRows();
    QCOMPARE(rows.size(), qsizetype(3)); // World, Gold, the total
    const QVariantMap line = rows.at(0).toMap();
    QCOMPARE(line.value(QStringLiteral("assetId")).toInt(), world);
    QCOMPARE(line.value(QStringLiteral("startText")).toString(), Fmt::money(1000.0, Fmt::Currency::EUR));
    QVERIFY(line.value(QStringLiteral("heldText")).toString().startsWith(Fmt::money(80.0, Fmt::Currency::EUR, true)));
    QCOMPARE(line.value(QStringLiteral("boughtText")).toString(), Fmt::money(520.0, Fmt::Currency::EUR));
    QVERIFY(line.value(QStringLiteral("boughtGainText")).toString().startsWith(Fmt::money(20.0, Fmt::Currency::EUR, true)));
    QCOMPARE(line.value(QStringLiteral("valueText")).toString(), Fmt::money(1620.0, Fmt::Currency::EUR));
    QCOMPARE(rows.at(1).toMap().value(QStringLiteral("soldText")).toString(), Fmt::money(60.0, Fmt::Currency::EUR));
    QVERIFY(rows.at(2).toMap().value(QStringLiteral("isTotal")).toBool());
    QVERIFY(rows.at(2).toMap().value(QStringLiteral("gainText")).toString().startsWith(Fmt::money(110.0, Fmt::Currency::EUR, true)));
    QCOMPARE(positions.yearKpis().size(), qsizetype(1)); // one currency
    QCOMPARE(positions.yearKpis().at(0).toList().at(0).toMap().value(QStringLiteral("value")).toString(),
             Fmt::money(90.0, Fmt::Currency::EUR, true));

    // The filters of the page.
    positions.setCategory(QStringLiteral("ETF"));
    QCOMPARE(positions.yearRows().size(), qsizetype(2));
    QVERIFY(!positions.yearHasSells());
    QCOMPARE(positions.year(), year);
}

// Investments > My positions: the lines held in every account, by account,
// by category or in one list, with the filters (PositionsController).
void DbWriteTest::positionsAreGroupedAndFiltered()
{
    Database& db = Database::instance();
    const int pea = db.addAccount(QStringLiteral("PEA"), QStringLiteral("PEA"), QString(), QStringLiteral("EUR"), QString(),
                                  Data::AccountKind::Investment);
    const int cto = db.addAccount(QStringLiteral("CTO"), QStringLiteral("CTO"), QString(), QStringLiteral("EUR"), QString(),
                                  Data::AccountKind::Investment);
    QVERIFY(pea >= 0 && cto >= 0);
    const QDate today = QDate::currentDate();
    // PEA: World 6 × 150 = 900 (cost 600), Bond 3 × 100 = 300. CTO: Gold 6 × 100 = 600.
    const int world = db.addInvestmentAsset(pea, QStringLiteral("ETF MSCI World"),
                                            {0, 0, today.addMonths(-6), Data::AssetOperationKind::Buy, 6, 100.0, 0},
                                            QStringLiteral("ETF"));
    QVERIFY(world >= 0);
    QVERIFY(db.setAssetPrices(today.addDays(-1), {{world, 150.0}}));
    QVERIFY(db.addInvestmentAsset(pea, QStringLiteral("Bond"), {0, 0, today.addMonths(-3), Data::AssetOperationKind::Buy, 3, 100.0, 0}) >= 0);
    const int gold = db.addInvestmentAsset(cto, QStringLiteral("Gold"),
                                           {0, 0, today.addMonths(-3), Data::AssetOperationKind::Buy, 6, 100.0, 0},
                                           QStringLiteral("Metals"));
    QVERIFY(gold >= 0);
    // A line sold out: not a position.
    const int sold = db.addInvestmentAsset(cto, QStringLiteral("Sold"), {0, 0, today.addMonths(-3), Data::AssetOperationKind::Buy, 1, 10.0, 0});
    QVERIFY(db.addAssetTrade({0, sold, today.addMonths(-1), Data::AssetOperationKind::Sell, 1, 12.0, 0}) >= 0);

    PositionsController positions;
    QVERIFY(positions.hasAccounts());
    QVERIFY(positions.hasLines());
    QCOMPARE(positions.totalText(), Fmt::money(1800.0, Fmt::Currency::EUR));
    QCOMPARE(positions.accountOptions().size(), qsizetype(3)); // All, PEA, CTO
    QCOMPARE(positions.categoryOptions().size(), qsizetype(4)); // All, ETF, Metals, No category

    // By account: PEA (2 lines of 2 categories: a sub-group for each, the
    // biggest first), then CTO (1 line: no sub-group).
    QVariantList rows = positions.rows();
    QCOMPARE(rows.size(), qsizetype(7));
    QVariantMap group = rows.at(0).toMap();
    QCOMPARE(group.value(QStringLiteral("type")).toString(), QStringLiteral("group"));
    QCOMPARE(group.value(QStringLiteral("label")).toString(), QStringLiteral("PEA"));
    QCOMPARE(group.value(QStringLiteral("valueText")).toString(), Fmt::money(1200.0, Fmt::Currency::EUR));
    QVariantMap subgroup = rows.at(1).toMap();
    QCOMPARE(subgroup.value(QStringLiteral("type")).toString(), QStringLiteral("subgroup"));
    QCOMPARE(subgroup.value(QStringLiteral("label")).toString(), QStringLiteral("ETF"));
    QCOMPARE(subgroup.value(QStringLiteral("valueText")).toString(), Fmt::money(900.0, Fmt::Currency::EUR));
    QCOMPARE(subgroup.value(QStringLiteral("groupKey")).toString(), group.value(QStringLiteral("key")).toString());
    QCOMPARE(rows.at(3).toMap().value(QStringLiteral("type")).toString(), QStringLiteral("subgroup"));
    QCOMPARE(rows.at(4).toMap().value(QStringLiteral("name")).toString(), QStringLiteral("Bond"));
    QVariantMap line = rows.at(2).toMap();
    QCOMPARE(line.value(QStringLiteral("subgroupKey")).toString(), subgroup.value(QStringLiteral("key")).toString());
    QCOMPARE(line.value(QStringLiteral("assetId")).toInt(), world);
    QCOMPARE(line.value(QStringLiteral("initials")).toString(), QStringLiteral("MW"));
    QCOMPARE(line.value(QStringLiteral("weight")).toDouble(), 0.5); // 900 of 1800
    QCOMPARE(line.value(QStringLiteral("tone")).toInt(), 1);
    QVERIFY(!line.value(QStringLiteral("online")).toBool());
    QCOMPARE(rows.at(5).toMap().value(QStringLiteral("label")).toString(), QStringLiteral("CTO"));
    QCOMPARE(rows.at(6).toMap().value(QStringLiteral("type")).toString(), QStringLiteral("line"));

    // The filters.
    positions.setAccountId(cto);
    QCOMPARE(positions.rows().size(), qsizetype(2));
    QCOMPARE(positions.totalText(), Fmt::money(600.0, Fmt::Currency::EUR));
    positions.setAccountId(-1);
    positions.setCategory(QStringLiteral("ETF"));
    QCOMPARE(positions.rows().size(), qsizetype(2));
    positions.setCategory(QString());
    positions.setSearch(QStringLiteral("bon"));
    QCOMPARE(positions.rows().size(), qsizetype(2)); // one category left in the PEA: no sub-group
    QCOMPARE(positions.rows().at(1).toMap().value(QStringLiteral("name")).toString(), QStringLiteral("Bond"));
    positions.setSearch(QString());

    // By category, and one list.
    positions.setGroupBy(QStringLiteral("category"));
    QCOMPARE(positions.rows().size(), qsizetype(6)); // ETF, Metals, No category: 3 groups
    positions.setGroupBy(QStringLiteral("none"));
    QCOMPARE(positions.rows().size(), qsizetype(3));
    QCOMPARE(positions.rows().first().toMap().value(QStringLiteral("assetId")).toInt(), world);

    QCOMPARE(PositionsController::initialsOf(QStringLiteral("TotalEnergies")), QStringLiteral("TE"));
    QCOMPARE(PositionsController::initialsOf(QStringLiteral("Bitcoin")), QStringLiteral("B"));
    QCOMPARE(PositionsController::initialsOf(QStringLiteral("ETF S&P 500")), QStringLiteral("SP"));
}

// Investments > Update: the linked lines, the lines to type, a save of the
// prices on one date, and the last updates (PriceUpdateController).
void DbWriteTest::pricesAreUpdatedOnTheUpdateTab()
{
    Database& db = Database::instance();
    const int pea = db.addAccount(QStringLiteral("PEA"), QStringLiteral("PEA"), QString(), QStringLiteral("EUR"), QString(),
                                  Data::AccountKind::Investment);
    QVERIFY(pea >= 0);
    const QDate today = QDate::currentDate();
    const int world = db.addInvestmentAsset(pea, QStringLiteral("World"),
                                            {0, 0, today.addMonths(-6), Data::AssetOperationKind::Buy, 10, 100.0, 0});
    const int gold = db.addInvestmentAsset(pea, QStringLiteral("Gold"),
                                           {0, 0, today.addMonths(-6), Data::AssetOperationKind::Buy, 4, 50.0, 0});
    QVERIFY(world >= 0 && gold >= 0);
    QVERIFY(db.setAssetPrices(today.addDays(-20), {{gold, 60.0}}));
    // World follows the online prices: 100 two days ago, then 102 today.
    QVERIFY(db.setInvestmentAssetMarketLink(world, {QStringLiteral("CW8.PA"), QStringLiteral("Amundi"), QStringLiteral("EUR")}));
    QVERIFY(db.setAssetOnlinePrices(world, QStringLiteral("CW8.PA"),
                                    {{today.addDays(-2), 100.0}, {today, 102.0}}));

    PriceUpdateController prices;
    QVERIFY(prices.hasAccounts());
    QCOMPARE(prices.onlineRows().size(), qsizetype(1));
    const QVariantMap online = prices.onlineRows().first().toMap();
    QCOMPARE(online.value(QStringLiteral("symbol")).toString(), QStringLiteral("CW8.PA"));
    QVERIFY(online.value(QStringLiteral("upToDate")).toBool());
    QCOMPARE(online.value(QStringLiteral("tone")).toInt(), 1);
    QCOMPARE(prices.onlineUpToDate(), 1);

    // Gold: a price of 20 days ago, so it is due.
    QCOMPARE(prices.manualRows().size(), qsizetype(1));
    QVERIFY(prices.manualRows().first().toMap().value(QStringLiteral("stale")).toBool());
    QCOMPARE(prices.dueCount(), 1);

    // The two fields of a row, and the change.
    QCOMPARE(prices.valueFor(gold, QStringLiteral("66")), QLocale().toString(264.0, 'f', 2));
    QCOMPARE(prices.priceFor(gold, QStringLiteral("264")), QLocale().toString(66.0, 'f', 2));
    QCOMPARE(prices.changeFor(gold, QStringLiteral("66")).value(QStringLiteral("tone")).toInt(), 1);
    QCOMPARE(prices.changeFor(gold, QStringLiteral("60")).value(QStringLiteral("text")).toString(), PriceUpdateController::tr("unchanged"));

    // The preview: 1020 + 4 × 66 = 1284, 24 more than with the saved price.
    const QVariantList entries{QVariantMap{{"assetId", gold}, {"price", QStringLiteral("66")}}};
    const QVariantMap preview = prices.preview(entries);
    QCOMPARE(preview.value(QStringLiteral("valueText")).toString(), Fmt::money(1284.0, Fmt::Currency::EUR));
    QCOMPARE(preview.value(QStringLiteral("deltaText")).toString(), Fmt::money(24.0, Fmt::Currency::EUR, true));
    QCOMPARE(preview.value(QStringLiteral("count")).toInt(), 1);

    // Errors, then the save.
    QVERIFY(!prices.save(today.toString(Qt::ISODate), {}));
    QVERIFY(!prices.save(today.toString(Qt::ISODate),
                         {QVariantMap{{"assetId", gold}, {"price", QStringLiteral("abc")}}}));
    QVERIFY(prices.error().contains(QStringLiteral("Gold")));
    QVERIFY2(prices.save(today.toString(Qt::ISODate), entries), qPrintable(prices.error()));
    QCOMPARE(prices.dueCount(), 0);
    QCOMPARE(prices.storedValueText(), Fmt::money(1284.0, Fmt::Currency::EUR));
    QCOMPARE(prices.history().size(), qsizetype(2));
    QCOMPARE(prices.history().first().toMap().value(QStringLiteral("ageText")).toString(), PriceUpdateController::tr("today"));
}

void DbWriteTest::savingsOperationsMoveTheBalance()
{
    // The page of a savings account: an operation added, changed or removed
    // moves today's balance by its amount, also when it is the first row.
    Database& db = Database::instance();
    const int livret = db.addAccount(QStringLiteral("Livret A"), QStringLiteral("Livret A"), QString(),
                                     QStringLiteral("EUR"), QString(), Data::AccountKind::Savings);
    QVERIFY(livret >= 0);
    const auto balance = [&db, livret]() {
        NetWorthCalc::AccountHistory history;
        history.rows = db.transactionsForAccount(livret);
        history.checkpoints = db.loadBalanceCheckpoints(livret);
        return NetWorthCalc::valueCentsAt(history, QDate::currentDate());
    };
    // One row of a statement: 1 000 € before it.
    Data::Transaction first = transaction(QStringLiteral("VIR"), QString(), QString());
    first.operationDate = QDate(2026, 3, 10);
    first.confirmationDate = QDate(2026, 3, 10);
    first.debit = 0.0;
    first.credit = 100.0;
    first.balanceAfter = 1100.0;
    first.sourceTemplate = QStringLiteral("test");
    QVERIFY(db.insertTransactions(livret, {first}));
    QCOMPARE(balance(), qint64(110000));

    SavingsAccountController page;
    page.setAccountId(livret);
    QVERIFY(page.exists());
    const auto rowAt = [&page](int index) { return page.operations().at(index).toMap(); };

    // Before the first row, then two identical ones.
    QVERIFY2(page.saveOperation(-1, QStringLiteral("deposit"), QStringLiteral("2026-01-05"), QStringLiteral("50,00"),
                                QString(), QString(), QString(), false), qPrintable(page.error()));
    QCOMPARE(balance(), qint64(115000));
    for (int i = 0; i < 2; ++i) {
        QVERIFY(page.saveOperation(-1, QStringLiteral("withdrawal"), QStringLiteral("2026-04-01"), QStringLiteral("20"),
                                   QStringLiteral("Trip"), QString(), QString(), false));
    }
    QCOMPARE(balance(), qint64(111000));
    QCOMPARE(page.operations().size(), 4);
    QCOMPARE(rowAt(0).value(QStringLiteral("kind")).toString(), QStringLiteral("withdrawal"));
    QVERIFY(!rowAt(0).value(QStringLiteral("imported")).toBool());
    QVERIFY(rowAt(2).value(QStringLiteral("imported")).toBool());

    // The first row: its amount, its day (after the statement row), removed.
    const int added = rowAt(3).value(QStringLiteral("id")).toInt();
    QVERIFY(page.saveOperation(added, QStringLiteral("deposit"), QStringLiteral("2026-01-05"), QStringLiteral("80"),
                               QStringLiteral("Gift"), QString(), QString(), false));
    QCOMPARE(balance(), qint64(114000));
    QVERIFY(page.saveOperation(added, QStringLiteral("deposit"), QStringLiteral("2026-05-01"), QStringLiteral("80"),
                               QStringLiteral("Gift"), QString(), QString(), false));
    QCOMPARE(balance(), qint64(114000));
    const int imported = rowAt(3).value(QStringLiteral("id")).toInt();
    QVERIFY(rowAt(3).value(QStringLiteral("imported")).toBool());
    QVERIFY(page.removeOperation(imported));
    QCOMPARE(balance(), qint64(104000));

    // Interest: found by its name; a deposit cannot say "interest".
    QVERIFY(page.saveOperation(-1, QStringLiteral("interest"), QStringLiteral("2026-06-30"), QStringLiteral("12.5"),
                               QString(), QString(), QString(), false));
    QCOMPARE(rowAt(0).value(QStringLiteral("kind")).toString(), QStringLiteral("interest"));
    QVERIFY(!page.saveOperation(-1, QStringLiteral("deposit"), QStringLiteral("2026-06-30"), QStringLiteral("5"),
                                QStringLiteral("Interest"), QString(), QString(), false));
    QVERIFY(!page.error().isEmpty());

    // Refused: an amount of 0, a text, a date that is not one.
    QVERIFY(!page.saveOperation(-1, QStringLiteral("deposit"), QStringLiteral("2026-06-30"), QStringLiteral("0"),
                                QString(), QString(), QString(), false));
    QVERIFY(!page.saveOperation(-1, QStringLiteral("deposit"), QStringLiteral("2026-06-30"), QStringLiteral("abc"),
                                QString(), QString(), QString(), false));
    QVERIFY(!page.saveOperation(-1, QStringLiteral("deposit"), QStringLiteral("30/06/2026"), QStringLiteral("5"),
                                QString(), QString(), QString(), false));
    QCOMPARE(balance(), qint64(105250));

    // An investment account has no rows. With no asset, its valuations have the
    // figures of a savings account (Account Details); with one, they do not count.
    const int pea = db.addAccount(QStringLiteral("PEA"), QStringLiteral("PEA"), QString(), QStringLiteral("EUR"),
                                  QString(), Data::AccountKind::Investment);
    QCOMPARE(db.addTransaction(pea, first), -1);
    page.setAccountId(pea);
    QVERIFY(page.exists());
    QVERIFY(db.addInvestmentAsset(pea, QStringLiteral("ETF World"), buyOn(QDate(2026, 1, 5), 1, 100, 0)) >= 0);
    page.reload();
    QVERIFY(!page.exists());

    // The list of the Savings overview.
    SavingsController overview;
    QCOMPARE(overview.accountRows().size(), 1);
    QCOMPARE(overview.accountRows().first().toMap().value(QStringLiteral("accountId")).toInt(), livret);
}

void DbWriteTest::regularOperationsOfTheCurrentAccounts()
{
    Database& db = Database::instance();
    const int main = db.addAccount(QStringLiteral("Main"), QString(), QString(), QStringLiteral("EUR"), QString());
    const int livret = db.addAccount(QStringLiteral("Livret A"), QString(), QString(), QStringLiteral("EUR"), QString(),
                                     Data::AccountKind::Savings);
    const QDate last = QDate::currentDate().addDays(-2);
    const auto row = [](const char* name, const char* category, const QDate& date, double debit, double credit) {
        Data::Transaction tx = transaction(QString::fromUtf8(name), QString::fromUtf8(category), QString());
        tx.operationDate = date;
        tx.confirmationDate = date;
        tx.debit = debit;
        tx.credit = credit;
        return tx;
    };
    QVector<Data::Transaction> rows;
    QVector<Data::Transaction> saved;
    for (int month = 3; month >= 0; --month) {
        const QDate date = last.addMonths(-month);
        rows.append(row("NETFLIX.COM", "Subscriptions", date, 15.0, 0));
        rows.append(row("LOYER SCI", "Housing", date, 800.0, 0));
        rows.append(row("SALAIRE ACME", "Income", date, 0, 2000.0));
        rows.append(row("VERS LIVRET", "", date, 100.0, 0));
        saved.append(row("DEPUIS COMPTE", "", date, 0, 100.0));
    }
    rows.append(row("ICLOUD ANNUEL", "Subscriptions", last.addDays(-1), 120.0, 0));
    QVERIFY(db.insertTransactions(main, rows));
    QVERIFY(db.insertTransactions(livret, saved));

    RegularOperationsController page;
    page.reload();
    // The rows of the Livret A are not searched. The largest first.
    QCOMPARE(page.suggestionCount(), 4);
    QStringList kinds;
    for (const QVariant& suggestion : page.suggestions()) {
        kinds.append(suggestion.toMap().value(QStringLiteral("kind")).toString());
    }
    QCOMPARE(kinds, QStringList({QStringLiteral("income"), QStringLiteral("bill"), QStringLiteral("transfer"),
                                 QStringLiteral("subscription")}));

    QVERIFY(page.refuse(2));
    QCOMPARE(page.suggestionCount(), 3);
    QVERIFY(!page.confirm(0, QStringLiteral("subscription"))); // money received is not a cost
    QCOMPARE(page.confirmAll(), 3);
    QCOMPARE(page.suggestionCount(), 0);
    QCOMPARE(page.groups().size(), 3);

    // The yearly payment, seen once: marked on its row.
    int yearly = -1;
    for (const Data::Transaction& tx : db.transactionsForAccount(main)) {
        if (tx.name == QStringLiteral("ICLOUD ANNUEL")) {
            yearly = tx.id;
        }
    }
    QVERIFY(page.setRhythmOfRow(yearly, 12));
    QCOMPARE(page.periodsByRow().value(QString::number(yearly)).toInt(), 12);
    QCOMPARE(page.periodsByRow().size(), 13);
    // 15 + 120 ÷ 12 a month. The rent is not a subscription.
    const auto kpi = [&page](int index) { return page.kpis().at(index).toMap(); };
    QCOMPARE(kpi(0).value(QStringLiteral("value")).toString(), Fmt::money(25.0));
    QCOMPARE(kpi(1).value(QStringLiteral("value")).toString(), Fmt::money(300.0));
    QCOMPARE(kpi(2).value(QStringLiteral("value")).toString(), Fmt::money(825.0));
    QCOMPARE(kpi(3).value(QStringLiteral("value")).toString(), Fmt::money(1175.0));

    // A change, then "not regular": the app does not suggest it again.
    const auto idOf = [&page](const char* name) {
        for (const QVariant& group : page.groups()) {
            for (const QVariant& line : group.toMap().value(QStringLiteral("rows")).toList()) {
                if (line.toMap().value(QStringLiteral("name")).toString() == QString::fromUtf8(name)) {
                    return line.toMap().value(QStringLiteral("id")).toInt();
                }
            }
        }
        return -1;
    };
    QVERIFY(page.change(idOf("NETFLIX.COM"), QStringLiteral(" Netflix "), QStringLiteral("bill"), 1));
    QVERIFY(idOf("Netflix") >= 0);
    QCOMPARE(kpi(0).value(QStringLiteral("value")).toString(), Fmt::money(10.0));
    QVERIFY(!page.change(idOf("Netflix"), QStringLiteral(" "), QStringLiteral("bill"), 1));
    QVERIFY(page.stop(idOf("Netflix")));
    QCOMPARE(page.suggestionCount(), 0);
    QVERIFY(page.setRhythmOfRow(yearly, 0));
    QVERIFY(!page.periodsByRow().contains(QString::number(yearly)));

    // Marked again: the refusal of before is gone.
    const qsizetype answers = db.loadRegularOperations().size();
    QVERIFY(page.setRhythmOfRow(yearly, 12));
    QCOMPARE(db.loadRegularOperations().size(), answers);

    // An account outside the net worth stays in the list, not in the totals.
    QVERIFY(db.setAccountInNetWorth(main, false));
    page.reload();
    QVERIFY(idOf("ICLOUD ANNUEL") >= 0);
    QCOMPARE(kpi(0).value(QStringLiteral("value")).toString(), Fmt::money(0.0));
}

void DbWriteTest::cashFlowOfOneAccount()
{
    Database& db = Database::instance();
    const int main = db.addAccount(QStringLiteral("Main"), QStringLiteral("CCP"), QStringLiteral("Day-to-day"),
                                   QStringLiteral("EUR"), QString());
    const int joint = db.addAccount(QStringLiteral("Joint"), QString(), QString(), QStringLiteral("USD"), QString());
    db.addAccount(QStringLiteral("Livret A"), QString(), QString(), QStringLiteral("EUR"), QString(),
                  Data::AccountKind::Savings);
    QVERIFY(db.setAccountInNetWorth(joint, false));

    const QDate today = QDate::currentDate();
    const auto row = [&today](const QString& name, double debit, double credit) {
        Data::Transaction tx = transaction(name, QStringLiteral("Groceries"), QString());
        tx.operationDate = today;
        tx.confirmationDate = today;
        tx.debit = debit;
        tx.credit = credit;
        return tx;
    };
    QVERIFY(db.insertTransactions(main, {row(QStringLiteral("Salary"), 0, 2000), row(QStringLiteral("Shop"), 150, 0),
                                         row(QStringLiteral("To savings"), 300, 0)}));
    QVERIFY(db.insertTransactions(joint, {row(QStringLiteral("Market"), 40, 0)}));
    for (const Data::Transaction& tx : db.transactionsForAccount(main)) {
        if (tx.name == QStringLiteral("To savings")) {
            QVERIFY(db.setInternalTransfer(tx.id, true));
        }
    }

    // The overview: the net worth only, but every current account in the list.
    CashFlowController page;
    QVERIFY(!page.exists());
    QCOMPARE(page.incomeValues().last().toDouble(), 2000.0);
    QCOMPARE(page.expenseValues().last().toDouble(), 150.0);
    QCOMPARE(page.accountRows().size(), 2);
    QCOMPARE(page.accountRows().first().toMap().value(QStringLiteral("accountId")).toInt(), main);
    QVERIFY(!page.accountRows().last().toMap().value(QStringLiteral("inNetWorth")).toBool());
    QCOMPARE(page.selectedMonthIso(), today.toString(QStringLiteral("yyyy-MM")));

    // One account: its transfers are apart, and the balance has all its rows.
    QSignalSpy changed(&page, &CashFlowController::changed);
    page.setAccountId(main);
    QCOMPARE(changed.count(), 1);
    QVERIFY(page.exists());
    QCOMPARE(page.accountDetails(), QStringLiteral("CCP · Day-to-day"));
    QCOMPARE(page.expenseValues().last().toDouble(), 150.0);
    QCOMPARE(page.monthTransfers(), -300.0);
    QVERIFY(page.accountRows().isEmpty());

    // Outside the net worth, in dollars.
    page.setAccountId(joint);
    QCOMPARE(page.incomeValues().last().toDouble(), 0.0);
    QCOMPARE(page.expenseValues().last().toDouble(), 40.0);
    QCOMPARE(page.monthTransfers(), 0.0);
    QCOMPARE(page.currencySymbol(), QStringLiteral("$"));
    QVERIFY(!page.inNetWorth());

    // An account that is gone.
    page.setAccountId(joint + 100);
    QVERIFY(!page.exists());
    QVERIFY(!page.hasData());
}

void DbWriteTest::currentAccountDetails()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("Main"), QStringLiteral("CCP"), QString(), QStringLiteral("EUR"), QString());
    const QDate today = QDate::currentDate();
    const QDate thisMonth(today.year(), today.month(), 1);
    const auto row = [](const QDate& date, const QString& category, double credit, double debit) {
        Data::Transaction tx = transaction(QStringLiteral("Row"), category, QString());
        tx.operationDate = date;
        tx.confirmationDate = date;
        tx.credit = credit;
        tx.debit = debit;
        return tx;
    };
    QVERIFY(db.addBalanceCheckpoint(account, thisMonth.addMonths(-14), 1000.0, QString()) >= 0);
    // Two full months in the period, and an old row before it.
    QVERIFY(db.insertTransactions(account, {
        row(thisMonth.addMonths(-13), QStringLiteral("Old"), 0, 100),
        row(thisMonth.addMonths(-2), QStringLiteral("Salary"), 2000, 0),
        row(thisMonth.addMonths(-2), QStringLiteral("Groceries"), 0, 300),
        row(thisMonth.addMonths(-1), QStringLiteral("Salary"), 2000, 0),
        row(thisMonth.addMonths(-1), QStringLiteral("Groceries"), 0, 500),
        row(thisMonth.addMonths(-1), QStringLiteral("Transfer"), 0, 900),
    }));
    for (const Data::Transaction& tx : db.transactionsForAccount(account)) {
        if (tx.category == QStringLiteral("Transfer")) {
            QVERIFY(db.setInternalTransfer(tx.id, true));
        }
    }

    CurrentAccountController page;
    page.setAccountId(account);
    page.setMonths(2);
    const auto value = [&page](int kpi, const char* key) {
        return page.kpis().at(kpi).toMap().value(QString::fromLatin1(key)).toString();
    };
    QCOMPARE(value(0, "value"), Fmt::money(3200.0));       // 1000 - 100 + 4000 - 800 - 900
    QCOMPARE(value(1, "value"), Fmt::money(2300.0, true)); // from 900
    QCOMPARE(value(2, "value"), Fmt::money(4000.0));
    QVERIFY2(value(2, "sub").contains(Fmt::money(2000.0)), qPrintable(value(2, "sub")));
    QCOMPARE(value(3, "value"), Fmt::money(800.0)); // the transfer is not spending
    QVERIFY2(value(3, "sub").contains(Fmt::money(400.0)), qPrintable(value(3, "sub")));
    QCOMPARE(value(4, "value"), Fmt::money(3200.0, true));
    QCOMPARE(value(5, "value"), Fmt::money(-900.0));
    QCOMPARE(page.barLabels().size(), 3);
    QCOMPARE(page.barSpending(), QVariantList({300.0, 500.0, 0.0}));
    QCOMPARE(page.spendingCategories().size(), 1);
    QCOMPARE(page.spendingCategories().first().toMap().value(QStringLiteral("value")).toDouble(), 800.0);
    QCOMPARE(page.operations().size(), 5);

    // Dates of the user: the month before last only. A wrong period changes nothing.
    QVERIFY(page.setCustomPeriod(thisMonth.addMonths(-2).toString(Qt::ISODate),
                                 thisMonth.addMonths(-1).addDays(-1).toString(Qt::ISODate)));
    QCOMPARE(value(2, "value"), Fmt::money(2000.0));
    QCOMPARE(value(1, "value"), Fmt::money(1700.0, true));
    QVERIFY(!page.setCustomPeriod(QStringLiteral("2026-13-01"), today.toString(Qt::ISODate)));
    QVERIFY(!page.setCustomPeriod(today.toString(Qt::ISODate), today.addDays(-1).toString(Qt::ISODate)));
    QCOMPARE(page.months(), CurrentAccountController::kCustom);
    QCOMPARE(value(2, "value"), Fmt::money(2000.0));

    // An account that is gone.
    page.setAccountId(account + 100);
    QVERIFY(!page.exists());
    QVERIFY(page.kpis().isEmpty());
}

void DbWriteTest::investmentAccountDetails()
{
    Database& db = Database::instance();
    const QDate today = QDate::currentDate();
    const int pea = db.addAccount(QStringLiteral("PEA"), QString(), QString(), QStringLiteral("EUR"), QString(),
                                  Data::AccountKind::Investment);
    const int other = db.addAccount(QStringLiteral("CTO"), QString(), QString(), QStringLiteral("EUR"), QString(),
                                    Data::AccountKind::Investment);
    const int etf = db.addInvestmentAsset(pea, QStringLiteral("ETF World"), buyOn(today.addMonths(-6), 10.5, 100, 2));
    QVERIFY(etf >= 0);
    QVERIFY(db.setAssetPrices(today, {{etf, 120.0}}));
    QVERIFY(db.addInvestmentAsset(other, QStringLiteral("Share"), buyOn(today, 1, 5000, 0)) >= 0);

    // One account by its id, not the total of the two.
    InvestmentOverviewController page;
    page.setAccountId(pea);
    QVERIFY(page.hasAssets());
    QCOMPARE(page.kpis().at(0).toMap().value(QStringLiteral("value")).toString(), Fmt::money(1260.0));
    QCOMPARE(page.kpis().at(1).toMap().value(QStringLiteral("value")).toString(), Fmt::money(1052.0));
    QCOMPARE(page.holdings().size(), 1);
    const QVariantMap line = page.holdings().first().toMap();
    QCOMPARE(line.value(QStringLiteral("gainText")).toString(), Fmt::money(208.0, true));
    QCOMPARE(line.value(QStringLiteral("quantityText")).toString(), QLocale().toString(10.5, 'f', 1));
    // The gain chart: value − money invested. The last point is the total gain.
    QCOMPARE(page.gainValues().size(), page.timestamps().size());
    QCOMPARE(page.gainValues().last().toDouble(), 208.0);
    for (int i = 0; i < page.gainValues().size(); ++i) {
        const double value = page.layers().first().toMap().value(QStringLiteral("upper")).toList().at(i).toDouble();
        QVERIFY(std::abs(page.gainValues().at(i).toDouble() - (value - page.investedValues().at(i).toDouble())) < 0.005);
    }
    QVERIFY(page.gainMin() <= 0);
    QVERIFY(page.gainMax() > 208.0);
    // The price updates are not trades.
    QCOMPARE(page.trades().size(), 1);
    QCOMPARE(page.trades().first().toMap().value(QStringLiteral("amountText")).toString(), Fmt::money(1052.0));

    // An account with no line: followed by its valuations.
    const int fund = db.addAccount(QStringLiteral("Fund"), QString(), QString(), QStringLiteral("EUR"), QString(),
                                   Data::AccountKind::Investment);
    QVERIFY(db.addBalanceCheckpoint(fund, today.addYears(-1), 1000.0, QString()) >= 0);
    QVERIFY(db.addBalanceCheckpoint(fund, today, 1100.0, QString()) >= 0);
    page.reload();
    page.setAccountId(fund);
    QVERIFY(!page.hasAssets());
    SavingsAccountController valued;
    valued.setAccountId(fund);
    QVERIFY(valued.exists());
    QCOMPARE(valued.kpis().first().toMap().value(QStringLiteral("value")).toString(), Fmt::money(1100.0));
    QCOMPARE(valued.yearLabels().size(), 2);
    double gains = 0;
    for (const QVariant& gain : valued.yearGains()) {
        gains += gain.toDouble();
    }
    QCOMPARE(gains, 100.0);
}

void DbWriteTest::savingsRateAndCeilingDriveTheForecast()
{
    Database& db = Database::instance();
    const QDate today = QDate::currentDate();
    // A Livret Jeune with the type Livret A.
    const int livret = db.addAccount(QStringLiteral("Livret Jeune"), QStringLiteral("Livret A"), QString(),
                                     QStringLiteral("EUR"), QString(), Data::AccountKind::Savings);
    QVERIFY(db.addBalanceCheckpoint(livret, today, 1500.0, QString()) >= 0);
    SavingsAccountController page;
    page.setAccountId(livret);
    QVERIFY(page.isSavings());
    QCOMPARE(page.ceilingMode(), QStringLiteral("legal"));
    QCOMPARE(page.legalCeilingText(), Fmt::money(22950.0));

    QVERIFY(!page.saveCeiling(QStringLiteral("own"), QStringLiteral("0")));
    QVERIFY(!page.error().isEmpty());
    QVERIFY2(page.saveCeiling(QStringLiteral("own"), QStringLiteral("1 600")), qPrintable(page.error()));
    QCOMPARE(page.ceilingMode(), QStringLiteral("own"));
    QCOMPARE(page.kpis().last().toMap().value(QStringLiteral("value")).toString(), Fmt::money(100.0));
    SavingsController overview;
    QCOMPARE(overview.goals().first().toMap().value(QStringLiteral("targetText")).toString(), Fmt::money(1600.0));

    // The rates: one a day, a number. The one of tomorrow is not the one of today.
    QVERIFY(!page.saveRate(-1, today.toString(Qt::ISODate), QStringLiteral("abc")));
    QVERIFY(!page.saveRate(-1, today.toString(Qt::ISODate), QString()));
    QVERIFY(!page.saveRate(-1, today.toString(Qt::ISODate), QStringLiteral("26")));
    QVERIFY(!page.saveRate(-1, QStringLiteral("2026-13-01"), QStringLiteral("2")));
    QVERIFY2(page.saveRate(-1, today.toString(Qt::ISODate), QStringLiteral("2,5")), qPrintable(page.error()));
    QVERIFY(!page.saveRate(-1, today.toString(Qt::ISODate), QStringLiteral("3")));
    QVERIFY(page.saveRate(-1, today.addDays(1).toString(Qt::ISODate), QStringLiteral("3")));
    QCOMPARE(page.rates().size(), 2);
    QCOMPARE(page.rates().first().toMap().value(QStringLiteral("state")).toString(), QStringLiteral("later"));
    const QVariantMap now = page.rates().last().toMap();
    QCOMPARE(now.value(QStringLiteral("state")).toString(), QStringLiteral("now"));
    QVERIFY(page.saveRate(now.value(QStringLiteral("id")).toInt(), today.toString(Qt::ISODate), QStringLiteral("2")));
    QVERIFY(page.removeRate(page.rates().first().toMap().value(QStringLiteral("id")).toInt()));
    QCOMPARE(page.rates().size(), 1);

    // The forecast: 100 fit, and the interest continues.
    SavingsForecastController forecast;
    QCOMPARE(forecast.accountId(), livret);
    QCOMPARE(forecast.percent(), 2.0);
    QCOMPARE(forecast.ceiling(), 1600.0);
    QCOMPARE(forecast.monthly(), 0.0); // no deposit yet
    forecast.setMonthly(50.0);
    QVariantMap end = forecast.forecastPoints().last().toMap();
    QCOMPARE(end.value(QStringLiteral("paid")).toDouble(), 1600.0);
    QVERIFY(end.value(QStringLiteral("value")).toDouble() > 1600.0);
    QCOMPARE(forecast.yearRows().size(), forecast.years() + 1);
    forecast.setPercent(0.0);
    QCOMPARE(forecast.forecastPoints().last().toMap().value(QStringLiteral("value")).toDouble(), 1600.0);
    forecast.reset();
    QCOMPARE(forecast.percent(), 2.0);
    QCOMPARE(forecast.monthly(), 0.0);

    // Two accounts: the total first. The one with no rate is named.
    const int ldds = db.addAccount(QStringLiteral("Other"), QString(), QString(), QStringLiteral("EUR"), QString(),
                                   Data::AccountKind::Savings);
    QVERIFY(db.addBalanceCheckpoint(ldds, today, 500.0, QString()) >= 0);
    forecast.reload();
    QCOMPARE(forecast.accountId(), livret); // still the same one
    forecast.setAccountIndex(0);
    QCOMPARE(forecast.accountId(), -1);
    QCOMPARE(forecast.accountRows().size(), 2);
    QCOMPARE(forecast.forecastPoints().first().toMap().value(QStringLiteral("value")).toDouble(), 2000.0);
    QVERIFY(forecast.noRateText().contains(QStringLiteral("Other")));

    // A project on the account: its own rate and ceiling first, then the ones that
    // the user gives. What does not fit under the ceiling counts too.
    ProjectsController projects;
    const int project = projects.create(static_cast<int>(ProjectTemplates::Kind::Generic));
    QVERIFY(project >= 0);
    ProjectController sheet;
    sheet.setProjectId(project);
    QVERIFY(sheet.setEventMonths(1, 24));
    QVERIFY(sheet.setAccountUsed(livret, true));
    QCOMPARE(sheet.accounts().value(QString::number(livret)).toMap().value(QStringLiteral("free")).toString(), ProjectText::money(1500.0));
    QVERIFY(sheet.setAccountField(livret, QStringLiteral("percent"), QStringLiteral("0")));
    QVERIFY(sheet.setAccountField(livret, QStringLiteral("monthly"), QStringLiteral("50 \u20ac")));
    QCOMPARE(sheet.accounts().value(QString::number(livret)).toMap().value(QStringLiteral("atDate")).toString(), ProjectText::money(2700.0));
    QCOMPARE(sheet.savings().value(QStringLiteral("notes")).toList().size(), 2); // above the ceiling
    // The account is removed: the project stays, without it.
    QVERIFY(db.removeAccount(livret));
    sheet.reload();
    QCOMPARE(sheet.projectId(), project);
    QVERIFY(sheet.usedAccounts().isEmpty());
}

namespace {
// The ids of the costs of the first purchase.
QVariantList firstCosts(const ProjectController& page)
{
    const QVariantList sections = page.eventGroups().first().toMap().value(QStringLiteral("sections")).toList();
    return sections.first().toMap().value(QStringLiteral("ids")).toList();
}
} // namespace

void DbWriteTest::projectsAreSavedAndEdited()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("PEA"), QString(), QString(), QStringLiteral("EUR"), QString(),
                                      Data::AccountKind::Investment);
    QVERIFY(db.addBalanceCheckpoint(account, QDate::currentDate(), 40000.0, QString()) >= 0);
    ProjectsController list;
    QVERIFY(list.cards().isEmpty()); // no example project
    QCOMPARE(list.templates().size(), 5);
    QCOMPARE(list.create(99), -1);
    const int id = list.create(static_cast<int>(ProjectTemplates::Kind::House));
    QVERIFY2(id >= 0, qPrintable(list.error()));
    QCOMPARE(list.cards().size(), 1);

    ProjectController page;
    page.setProjectId(id);
    const QVariantList costs = firstCosts(page);
    QCOMPARE(costs.size(), 5);
    const int price = costs.first().toInt();
    const int notary = costs.at(1).toInt();
    const auto line = [&page](int lineId, const char* key) {
        return page.lines().value(QString::number(lineId)).toMap().value(QLatin1String(key)).toString();
    };
    QCOMPARE(line(notary, "value"), ProjectText::money(20000.0));

    // A field that is edited keeps its row: only a new row changes the layout.
    QSignalSpy layout(&page, &ProjectController::layoutChanged);
    QVERIFY(page.setLineFormula(price, QStringLiteral("300 000")));
    QCOMPARE(line(notary, "value"), ProjectText::money(24000.0));
    QVERIFY(page.setLineName(price, QStringLiteral("  [Le] prix;  ")));
    QCOMPARE(line(price, "name"), QStringLiteral("Le prix"));
    QCOMPARE(line(notary, "formula"), QStringLiteral("8 % * [Le prix]"));
    QVERIFY(!page.setLineName(price, line(notary, "name")));
    QVERIFY(!page.setLineName(price, QStringLiteral("  ")));
    QVERIFY(page.setLineFormula(notary, QStringLiteral("[Nothing]")));
    QVERIFY(!line(notary, "error").isEmpty());
    QCOMPARE(page.events().value(QStringLiteral("1")).toMap().value(QStringLiteral("total")).toString(), QStringLiteral("To correct"));
    QVERIFY(page.presentation().isEmpty());
    page.undo();
    QCOMPARE(line(notary, "value"), ProjectText::money(24000.0));
    layout.clear();
    const int added = page.addLine(static_cast<int>(Data::ProjectSection::Cost), 1);
    QVERIFY(added > 0);
    QCOMPARE(layout.size(), 1);
    QVERIFY(page.removeLine(added));

    // The accounts: 40 000 less 10 000, then 200 a month.
    QVERIFY(page.setAccountUsed(account, true));
    QVERIFY(page.setAccountField(account, QStringLiteral("keep"), QStringLiteral("10 000")));
    QVERIFY(page.setAccountField(account, QStringLiteral("monthly"), QStringLiteral("200")));
    QVERIFY(page.setAccountField(account, QStringLiteral("percent"), QStringLiteral("7 %")));
    QVERIFY(!page.setAccountField(account, QStringLiteral("percent"), QStringLiteral("101")));
    QVERIFY(!page.setAccountField(account, QStringLiteral("keep"), QStringLiteral("abc")));
    QVERIFY(page.setEventMonths(1, 12));
    const double expected = (30000 * 1.07) + (200 * 0.07 / (std::pow(1.07, 1.0 / 12) - 1));
    QCOMPARE(page.accounts().value(QString::number(account)).toMap().value(QStringLiteral("atDate")).toString(), ProjectText::money(expected));
    QVERIFY(!page.setEventDate(1, 2000, 1));

    // Later: more savings, a smaller loan.
    const QVariantList dates = page.dateTable().value(QStringLiteral("rows")).toList();
    QCOMPARE(dates.size(), 4); // not today
    QVERIFY(dates.first().toMap().value(QStringLiteral("current")).toBool());

    // The loan: the field that the app found keeps its value.
    const int loan = page.loanIds().first().toInt();
    const auto loanText = [&page, loan](const char* key) {
        return page.loans().value(QString::number(loan)).toMap().value(QLatin1String(key)).toString();
    };
    QVERIFY(!page.setLoanField(loan, QStringLiteral("payment"), QStringLiteral("1")));
    QVERIFY(page.setLoanUnknown(loan, 1));
    QCOMPARE(loanText("months"), QStringLiteral("240 months"));
    QCOMPARE(page.loans().value(QString::number(loan)).toMap().value(QStringLiteral("hints")).toMap()
                 .value(QStringLiteral("months")).toString(), QStringLiteral("20 years"));
    QVERIFY(page.setLoanField(loan, QStringLiteral("rate"), QStringLiteral("3")));
    QCOMPARE(loanText("rate"), QStringLiteral("3 %"));
    QVERIFY(page.setLoanEnd(loan, QDate::currentDate().year() + 2, 6));
    QVERIFY(page.setLoanName(loan, QStringLiteral("Bank")));

    // The income of the project: the maximum payment is 35 % of it.
    const auto maximum = [&page, loan]() {
        return page.loans().value(QString::number(loan)).toMap().value(QStringLiteral("hints")).toMap()
            .value(QStringLiteral("maxPayment")).toString();
    };
    const QString before = maximum();
    QVERIFY(!page.income().value(QStringLiteral("custom")).toBool());
    QVERIFY(!page.setIncome(QStringLiteral("abc")));
    QVERIFY(!page.setIncome(QStringLiteral("-1")));
    QVERIFY(page.setIncome(QStringLiteral("4 000 \u20ac")));
    QCOMPARE(page.income().value(QStringLiteral("text")).toString(), ProjectText::money(4000.0));
    QCOMPARE(maximum(), QStringLiteral("= ") + ProjectText::money(1400.0));
    QVERIFY(page.setIncome(QString()));
    QVERIFY(!page.income().value(QStringLiteral("custom")).toBool());
    QCOMPARE(maximum(), before);
    QVERIFY(page.setIncome(QStringLiteral("4000")));

    // All of it is in the database.
    ProjectController again;
    again.setProjectId(id);
    QCOMPARE(again.lines(), page.lines());
    QCOMPARE(again.loans(), page.loans());
    QCOMPARE(again.income(), page.income());
    QCOMPARE(again.accounts(), page.accounts());
    QCOMPARE(again.script(), page.script());
    QVERIFY(!again.canUndo());

    // A copy has all of the project, and its changes do not touch the first one.
    const QString name = page.name();
    const int copy = list.duplicate(id);
    QVERIFY(copy >= 0 && copy != id);
    const int second = list.duplicate(id);
    QCOMPARE(list.cards().size(), 3);
    QCOMPARE(list.duplicate(9999), -1);
    ProjectController copied;
    copied.setProjectId(second);
    QCOMPARE(copied.name(), name + QStringLiteral(" (copy 2)"));
    copied.setProjectId(copy);
    QCOMPARE(copied.name(), name + QStringLiteral(" (copy)"));
    QCOMPARE(copied.lines().size(), page.lines().size());
    QCOMPARE(copied.events(), page.events());
    QCOMPARE(copied.loans().size(), page.loans().size());
    QCOMPARE(copied.usedAccounts(), page.usedAccounts());
    QCOMPARE(copied.income(), page.income());
    QCOMPARE(copied.dateText(), page.dateText());
    QVERIFY(copied.setIncome(QStringLiteral("5000")));
    QVERIFY(copied.removeLine(firstCosts(copied).last().toInt()));
    QVERIFY(list.rename(copy, QStringLiteral("  Plan  B ")));
    QVERIFY(!list.rename(copy, QStringLiteral("  ")));
    QVERIFY(!list.rename(9999, QStringLiteral("Plan C")));
    copied.reload();
    QCOMPARE(copied.name(), QStringLiteral("Plan B"));
    again.reload();
    QCOMPARE(again.name(), name);
    QCOMPARE(again.lines(), page.lines());
    QCOMPARE(again.income(), page.income());
    QVERIFY(list.remove(second));
    QVERIFY(list.remove(copy));
    again.reload();
    QCOMPARE(again.lines(), page.lines());

    QVERIFY(list.remove(id));
    QVERIFY(list.cards().isEmpty());
    again.reload();
    QCOMPARE(again.projectId(), -1);
    QVERIFY(!again.setName(QStringLiteral("Gone")));
}

void DbWriteTest::projectResourcesAreSafeLinks()
{
    QStringList ids;
    for (const QVariant& subject : ProjectResources::subjects()) {
        ids.append(subject.toMap().value("id").toString());
        QStringList urls;
        for (const QVariant& topic : subject.toMap().value("topics").toList()) {
            const QVariantList links = topic.toMap().value("links").toList();
            QVERIFY(!links.isEmpty());
            for (const QVariant& entry : links) {
                const QVariantMap link = entry.toMap();
                const QUrl url(link.value("url").toString(), QUrl::StrictMode);
                QVERIFY2(url.isValid() && url.scheme() == QLatin1String("https"), qPrintable(link.value("url").toString()));
                QVERIFY(ProjectResources::contains(url));
                QVERIFY(!link.value("title").toString().isEmpty() && !link.value("text").toString().isEmpty());
                QVERIFY(!link.value("source").toString().isEmpty() && !link.value("host").toString().isEmpty());
                urls.append(url.toString());
            }
        }
        QCOMPARE(urls.removeDuplicates(), 0);
    }
    const auto subject = [&ids](const char* script) {
        const QString id = ProjectResources::subjectOf(ProjectScript::make(QString::fromUtf8(script)));
        return ids.contains(id) ? id : QString();
    };
    QCOMPARE(subject("achat \"Appartement 1\""), QStringLiteral("realEstate"));
    QCOMPARE(subject("purchase \"House\"\npurchase \"Car\""), QStringLiteral("realEstate"));
    QCOMPARE(subject("achat \"Voiture\""), QStringLiteral("car"));
    QCOMPARE(subject("project \"Automatic trip\"\npurchase \"Trip\""), QStringLiteral("other"));
    // Another address does not open.
    QVERIFY(!ProjectResources::contains(QUrl(QStringLiteral("https://www.service-public.gouv.fr/"))));
    QVERIFY(!ProjectResources::contains(QUrl(QStringLiteral("file:///etc/passwd"))));
}

void DbWriteTest::projectTemplatesHaveNoError()
{
    const auto check = [this]() {
        for (const ProjectTemplates::Kind kind : ProjectTemplates::kKinds) {
            const Data::Project project = ProjectTemplates::make(kind, QDate::currentDate());
            QVERIFY(Data::isValidProject(project));
            QVERIFY(!project.name.isEmpty() && project.events.first().date > QDate::currentDate());
            const ProjectCase entry(project, ProjectContext::load());
            const QVector<Data::ProjectProblem> problems = entry.problems();
            QVERIFY2(problems.isEmpty(), qPrintable(project.name + QStringLiteral(": ") + (problems.isEmpty() ? QString() : problems.first().text)));
        }
    };
    check();
    // The figures and the functions of the formulas are in French too.
    const QLocale before;
    QLocale::setDefault(QLocale(QLocale::French, QLocale::France));
    check();
    QLocale::setDefault(before);

    // Two flats: a longer time makes buying cheaper than renting.
    ProjectsController list;
    ProjectController page;
    page.setProjectId(list.create(static_cast<int>(ProjectTemplates::Kind::TwoFlats)));
    const QVariantMap comparison = page.comparison();
    QCOMPARE(comparison.value(QStringLiteral("months")).toInt(), 24);
    QVERIFY(comparison.value(QStringLiteral("verdict")).toString().contains(QStringLiteral("more than \"Rent\"")));
    // A high rent, and a longer time.
    const QVariantMap lines = page.lines();
    const auto rent = std::find_if(lines.cbegin(), lines.cend(), [](const QVariant& line) {
        return line.toMap().value(QStringLiteral("name")).toString() == QStringLiteral("rent");
    });
    QVERIFY(rent != lines.cend());
    QVERIFY(page.setLineFormula(rent.key().toInt(), QStringLiteral("1500")));
    page.setHolding(120);
    page.setHolding(118);
    QVERIFY(page.comparison().value(QStringLiteral("verdict")).toString().contains(QStringLiteral("less than \"Rent\"")));
    page.undo(); // the slider is one step
    QCOMPARE(page.comparison().value(QStringLiteral("months")).toInt(), 24);
    page.undo();
    QVERIFY(!page.canUndo());
    // The three situations of the script, over the same ten years.
    const QVariantMap situations = page.situations();
    QCOMPARE(situations.value(QStringLiteral("rows")).toList().size(), 3);
    QVERIFY(situations.value(QStringLiteral("verdict")).toString().contains(QStringLiteral("leaves the most")));
    const QVariantList series = page.situationsChart().value(QStringLiteral("series")).toList();
    QCOMPARE(series.size(), 3);
    for (const QVariant& entry : series) {
        QCOMPARE(entry.toMap().value(QStringLiteral("points")).toList().size(), 121);
    }
    QVERIFY(!page.comparisonChart().isEmpty() && !page.debtChart().isEmpty() && page.savingsChart().isEmpty());
    QVERIFY(!page.presentation().isEmpty());
}

void DbWriteTest::projectShowsOneSituation()
{
    ProjectsController list;
    const int id = list.createFrom(QStringLiteral(
        "project \"P\"\npurchase \"Flat\" in 12 months\n price = 50 000\nfunding\n family = 45 000\nevery month\n charges = 100 # of the building\n"
        "timeline\nevery month before \"Flat\"\n rent = 600\noutlook\n until = December 2045\n budget a month = 1 500\n return = 0 %\n"
        "situation \"Buy\"\n purchases = all\nsituation \"Rent\"\n purchases = none\nextra savings\n gift = 1 000\n"
        "once after 24 months\n moving = 500\n"
        "graph \"Both\"\n buy = [Buy.net worth]\n rent only = [Rent.net worth]\nbars \"End\"\n goods = [Buy.goods]\nresults\n mine = [outlook.savings]\n"));
    QVERIFY(id >= 0);
    ProjectController page;
    page.setProjectId(id);
    QVERIFY2(!page.presentation().isEmpty(), qPrintable(page.alerts().value(0).toMap().value(QStringLiteral("text")).toString()));
    QCOMPARE(page.situationNames(), (QStringList{QStringLiteral("Buy"), QStringLiteral("Rent")}));
    QCOMPARE(page.shownSituation(), 0);
    // Before the purchase, and after it.
    const QVariantList phases = page.phases().value(QStringLiteral("rows")).toList();
    QCOMPARE(phases.size(), 2);
    const auto cell = [](const QVariant& row, int index) {
        return row.toMap().value(QStringLiteral("cells")).toStringList().value(index).remove(QRegularExpression(QStringLiteral("[^0-9-]")));
    };
    QCOMPARE(cell(phases.at(0), 1), QStringLiteral("600"));
    QCOMPARE(cell(phases.at(0), 2), QStringLiteral("900"));
    QCOMPARE(cell(phases.at(1), 1), QStringLiteral("100"));
    QCOMPARE(cell(phases.at(1), 2), QStringLiteral("1400"));
    // The gift of the family is not a gain: 7 200 of rent, then 100 a month.
    const int months = ((2045 - QDate::currentDate().year()) * 12) + 12 - QDate::currentDate().month();
    const QVariantList rows = page.situations().value(QStringLiteral("rows")).toList();
    QCOMPARE(cell(rows.at(0), 2).toInt(), 7200 + ((months - 12) * 100));
    QCOMPARE(cell(rows.at(1), 2).toInt(), (months * 600) + 500);
    QCOMPARE(cell(rows.at(1), 4).toInt(), 1000 + (months * 900) - 500);

    // The graphs of the script, and the comments.
    const QVariantList graphs = page.graphs();
    QCOMPARE(graphs.size(), 2);
    QCOMPARE(page.graphChart(graphs.at(0).toMap().value(QStringLiteral("id")).toInt()).value(QStringLiteral("series")).toList().size(), 2);
    QCOMPARE(graphs.at(1).toMap().value(QStringLiteral("bars")).toList().size(), 1);
    const QVariantMap lines = page.lines();
    QVERIFY(std::any_of(lines.cbegin(), lines.cend(), [](const QVariant& line) {
        return line.toMap().value(QStringLiteral("note")).toString() == QStringLiteral("of the building");
    }));

    // The other situation: nothing to buy, and the same table.
    page.setShownSituation(1);
    QCOMPARE(page.shownSituation(), 1);
    QVERIFY(page.events().value(QStringLiteral("1")).toMap().value(QStringLiteral("skipped")).toBool());
    QCOMPARE(page.eventOrder().size(), 1);
    QCOMPARE(page.situations().value(QStringLiteral("rows")).toList(), rows);
    QVERIFY(!page.presentation().isEmpty() && page.debtChart().isEmpty());
    page.setShownSituation(2);
    QCOMPARE(page.shownSituation(), 1);

    // A new line goes under its period.
    const QVariantList groups = page.otherGroups();
    const auto period = std::find_if(groups.cbegin(), groups.cend(), [](const QVariant& group) {
        return group.toMap().value(QStringLiteral("title")).toString().startsWith(QStringLiteral("Every month before"));
    });
    QVERIFY(period != groups.cend());
    const int line = page.addLineTo(period->toMap().value(QStringLiteral("part")).toInt());
    QVERIFY(line > 0);
    QVERIFY(page.setLineFormula(line, QStringLiteral("50")));
    QCOMPARE(cell(page.situations().value(QStringLiteral("rows")).toList().at(1), 2).toInt(), (months * 650) + 500);
}

// Each text of the panel of the script editor works in a script, in both languages.
void DbWriteTest::projectLibraryIsTrue()
{
    struct Words {
        QLocale locale;
        QString flat;
        QString loan;
        QString outlook;
        QString results;
        QString sale;
    };
    const QVector<Words> languages = {
        {QLocale(QLocale::English, QLocale::UnitedStates), QStringLiteral("purchase \"Flat\" in 12 months\n price = 200 000\n"),
         QStringLiteral("loan \"Loan\"\n"), QStringLiteral("outlook\n"), QStringLiteral("results\n"),
         QStringLiteral("sale \"Flat\" after 24 months\n price = 200 000\n")},
        {QLocale(QLocale::French, QLocale::France), QStringLiteral("achat \"T2\" dans 12 mois\n prix = 200 000\n"),
         QStringLiteral("prêt \"Prêt\"\n"), QStringLiteral("bilan\n"), QStringLiteral("résultats\n"),
         QStringLiteral("vente \"T2\" après 24 mois\n prix = 200 000\n")},
    };
    const QLocale before;
    const ProjectContext context = ProjectContext::load();
    for (const Words& words : languages) {
        QLocale::setDefault(words.locale);
        const QString rate = QStringLiteral("rate = 3 %\n duration = 240\n");
        const QString base = words.flat + words.loan + QLatin1Char(' ') + rate + words.sale;
        for (const QVariant& group : ProjectLibrary::words()) {
            const QString id = group.toMap().value(QStringLiteral("id")).toString();
            const QVariantList entries = group.toMap().value(QStringLiteral("entries")).toList();
            QVERIFY(!entries.isEmpty());
            for (const QVariant& value : entries) {
                const QVariantMap entry = value.toMap();
                const QString inserted = entry.value(QStringLiteral("insert")).toString();
                QVERIFY2(!entry.value(QStringLiteral("text")).toString().isEmpty() && !entry.value(QStringLiteral("type")).toString().isEmpty(), qPrintable(inserted));
                const QString text = QString(inserted).remove(QLatin1Char('{')).remove(QLatin1Char('}'));
                QString script;
                if (id == QStringLiteral("loan")) {
                    script = words.flat + words.loan + text;
                } else if (id == QStringLiteral("outlook")) {
                    script = words.outlook + text + (text.contains(QStringLiteral(" = 1 700")) || text.contains(QStringLiteral(" = 900")) ? QString() : QStringLiteral("\nsavings a month = 1"));
                } else if (id == QStringLiteral("blocks") || id == QStringLiteral("graphs") || id == QStringLiteral("timeline")) {
                    // Under the purchase that it names, and with an outlook.
                    QVERIFY2(ProjectScript::keywordLength(text.section(QLatin1Char('\n'), 0, 0)) > 0, qPrintable(text));
                    const bool second = text.startsWith(QStringLiteral("sale")) || text.startsWith(QStringLiteral("vente"));
                    const bool outlook = text.startsWith(words.outlook);
                    script = (second ? words.flat : words.flat + words.sale + QStringLiteral("purchase \"New\" in 40 months\n price = 1\n")) + text
                        + (outlook ? QString() : QStringLiteral("\noutlook\n budget a month = 2 000\n"));
                } else if (id == QStringLiteral("writing")) {
                    script = words.results + text + (text.startsWith(QLatin1Char('#')) ? QStringLiteral("\n a = 1") : QString());
                } else {
                    script = base + QStringLiteral("outlook\n budget a month = 2 000\n") + words.results + QStringLiteral(" a = ") + text + QLatin1Char('\n');
                }
                const ProjectCase entryCase(ProjectScript::make(script), context);
                const QVector<Data::ProjectProblem> problems = id == QStringLiteral("loan") ? entryCase.project().problems : entryCase.problems();
                QVERIFY2(problems.isEmpty(), qPrintable(script + QStringLiteral("\n-> ") + (problems.isEmpty() ? QString() : problems.first().text)));
            }
        }
        // The names of a script are what a formula can use.
        const ProjectCase entryCase(ProjectScript::make(base), context);
        const QVariantList names = ProjectLibrary::names(entryCase, context);
        QVERIFY(names.size() >= 2);
        for (const QVariant& group : names) {
            for (const QVariant& value : group.toMap().value(QStringLiteral("entries")).toList()) {
                const QString text = value.toMap().value(QStringLiteral("insert")).toString();
                const ProjectCase used(ProjectScript::make(base + words.results + QStringLiteral(" a = ") + text), context);
                QVERIFY2(used.problems().isEmpty(), qPrintable(text));
            }
        }
    }
    QLocale::setDefault(before);
}

void DbWriteTest::projectScriptDefinesTheProject()
{
    Database& db = Database::instance();
    const int account = db.addAccount(QStringLiteral("PEA"), QString(), QString(), QStringLiteral("EUR"), QString(),
                                      Data::AccountKind::Investment);
    QVERIFY(db.addBalanceCheckpoint(account, QDate::currentDate(), 90000.0, QString()) >= 0);
    ProjectsController list;
    QCOMPARE(list.createFrom(QStringLiteral("  ")), -1);
    // A script with errors is saved: the user finishes it later.
    const int id = list.createFrom(QStringLiteral("purchase \"Car\" in 6 months\n price = 20 000\nloan \"Bank\"\n rate = 5 %\n duration = 4 years\noops"));
    QVERIFY2(id >= 0, qPrintable(list.error()));
    ProjectController page;
    page.setProjectId(id);
    QCOMPARE(page.name(), QStringLiteral("New project"));
    QVERIFY(!page.script().contains(QStringLiteral("in 6 months"))); // a fixed month
    QVERIFY(page.alerts().first().toMap().value(QStringLiteral("text")).toString().contains(QStringLiteral("1 line to correct")));
    QVERIFY(page.presentation().isEmpty());

    // Typing is one step of undo, whatever the number of keys.
    const QString before = page.script();
    QString script = before;
    script.remove(QStringLiteral("\noops"));
    QVERIFY(page.setScript(script, true));
    script += QStringLiteral("\npurchase \"House\" after \"Car\" 24 months\n price = 50 000\n");
    QVERIFY(page.setScript(script, true));
    QVERIFY(page.setScript(script, false));
    QCOMPARE(page.summary(), QStringLiteral("2 purchases"));
    QCOMPARE(page.eventGroups().size(), 2);
    page.undo();
    QCOMPARE(page.script(), before);
    QVERIFY(!page.canUndo());
    QVERIFY(page.setScript(script, false));
    QVERIFY(!page.setScript(QString(), false));

    // The savings are more than the price: no loan, and what is left.
    QVERIFY(page.setAccountUsed(account, true));
    const auto figure = [&page](const char* step, int index) {
        return page.events().value(QLatin1String(step)).toMap().value(QStringLiteral("figures")).toList().at(index).toMap()
            .value(QStringLiteral("value")).toString();
    };
    QCOMPARE(figure("1", 2), ProjectText::money(0));
    QCOMPARE(figure("1", 3), ProjectText::money(70000));
    QCOMPARE(figure("2", 3), ProjectText::money(20000));
    const QString loan = page.loanIds().first().toString();
    const QVariantMap card = page.loans().value(loan).toMap();
    QVERIFY(!card.contains(QStringLiteral("results")));
    const QString text = card.value(QStringLiteral("notes")).toList().first().toMap().value(QStringLiteral("text")).toString();
    QVERIFY2(text.contains(QStringLiteral("No loan is needed")) && text.contains(ProjectText::money(70000)), qPrintable(text));
    QCOMPARE(page.kpis().last().toMap().value(QStringLiteral("value")).toString(), ProjectText::money(20000));
    QVERIFY(page.debtChart().isEmpty());

    // The buttons of Calculations change the script.
    QSignalSpy layout(&page, &ProjectController::layoutChanged);
    const int sale = page.addSale(1);
    QCOMPARE(sale, 3);
    QCOMPARE(page.addSale(1), -1);
    QCOMPARE(layout.size(), 1);
    QVERIFY(page.setEventDelay(sale, QStringLiteral("12")));
    QVERIFY(page.script().contains(QStringLiteral("sale \"Car\" after 12 months")));
    QCOMPARE(figure("2", 0), ProjectText::money(90000)); // the car is sold at its price
    QCOMPARE(layout.size(), 1); // no new row
    QVERIFY(page.setEventName(1, QStringLiteral("Van")));
    QVERIFY(page.script().contains(QStringLiteral("after \"Van\" 24 months")));
    QVERIFY(!page.setEventName(1, QStringLiteral("House")));
    const int bike = page.addPurchase();
    QCOMPARE(bike, 4);
    QVERIFY(page.addLoan(bike) > 0);
    QCOMPARE(page.addLoan(sale), -1);
    QVERIFY(page.removeEvent(1));
    QCOMPARE(page.summary(), QStringLiteral("2 purchases"));
    QVERIFY(!page.removeEvent(9));

    // The editor gives the errors by line, and the dates.
    ProjectScriptChecker checker;
    checker.setProjectId(id);
    checker.setScript(QStringLiteral("purchase \"A\" in 2 months\n price = 30 000\n x = [y]\nhello"));
    checker.check();
    QCOMPARE(checker.problems().size(), 2);
    QCOMPARE(checker.problems().first().toMap().value(QStringLiteral("line")).toInt(), 3);
    checker.setScript(QStringLiteral("purchase \"A\" in 2 months\n price = 30 000"));
    checker.check();
    QVERIFY(checker.problems().isEmpty());
    QVERIFY(checker.events().first().toMap().value(QStringLiteral("detail")).toString().contains(ProjectText::money(60000)));
    QVERIFY(checker.guide().contains(QStringLiteral("purchase")));
    QVERIFY(checker.readFile(QUrl::fromLocalFile(QStringLiteral("/no/such/file"))).isEmpty());
}

void DbWriteTest::savingsValuationsAreChecked()
{
    Database& db = Database::instance();
    const int ldds = db.addAccount(QStringLiteral("LDDS"), QStringLiteral("LDDS"), QString(), QStringLiteral("EUR"),
                                   QString(), Data::AccountKind::Savings);
    SavingsAccountController page;
    page.setAccountId(ldds);
    QVERIFY2(page.saveValuation(-1, QStringLiteral("2026-01-01"), QStringLiteral("8 000"), QStringLiteral("statement")),
             qPrintable(page.error()));
    QVERIFY(page.saveOperation(-1, QStringLiteral("deposit"), QStringLiteral("2026-02-01"), QStringLiteral("300"),
                               QString(), QString(), QString(), false));
    QVERIFY(page.saveValuation(-1, QStringLiteral("2026-03-01"), QStringLiteral("8 320"), QString()));
    QCOMPARE(page.valuations().size(), 2);
    QCOMPARE(page.lastValuationIso(), QStringLiteral("2026-03-01"));
    QVariantMap last = page.valuations().first().toMap();
    QCOMPARE(last.value(QStringLiteral("gapTone")).toInt(), 1); // 20 € that no row explains
    // They are a gain, not money paid in.
    QCOMPARE(page.kpis().at(1).toMap().value(QStringLiteral("value")).toString(), Fmt::money(8300.0));
    QCOMPARE(page.kpis().at(2).toMap().value(QStringLiteral("value")).toString(), Fmt::money(20.0, true));
    QVERIFY(!page.gainNote().isEmpty());
    QCOMPARE(page.values().last().toDouble(), 8320.0);
    QCOMPARE(page.paidInValues().last().toDouble(), 8300.0);
    SavingsController overview;
    QCOMPARE(overview.accountRows().first().toMap().value(QStringLiteral("gainText")).toString(), Fmt::money(20.0, true));
    QVERIFY(page.valuations().last().toMap().value(QStringLiteral("expectedText")).toString().isEmpty());

    // One a day, none after today, a number.
    QVERIFY(!page.saveValuation(-1, QStringLiteral("2026-03-01"), QStringLiteral("1"), QString()));
    QVERIFY(!page.saveValuation(-1, QDate::currentDate().addDays(1).toString(Qt::ISODate), QStringLiteral("1"), QString()));
    QVERIFY(!page.saveValuation(-1, QStringLiteral("2026-03-02"), QString(), QString()));
    QCOMPARE(page.valuations().size(), 2);

    // Changed: its own day stays free for it.
    const int id = last.value(QStringLiteral("id")).toInt();
    QVERIFY(page.saveValuation(id, QStringLiteral("2026-03-01"), QStringLiteral("8300"), QStringLiteral("fixed")));
    last = page.valuations().first().toMap();
    QCOMPARE(last.value(QStringLiteral("gapTone")).toInt(), 0);
    QVERIFY(page.gainNote().isEmpty());
    QCOMPARE(last.value(QStringLiteral("note")).toString(), QStringLiteral("fixed"));
    QVERIFY(page.removeValuation(id));
    QCOMPARE(page.lastValuationIso(), QStringLiteral("2026-01-01"));
    QVERIFY(!db.updateBalanceCheckpoint(id, QDate(2026, 3, 1), 1.0, QString())); // gone
}

void DbWriteTest::transferIsLinkedToATrade()
{
    // A debit of the checking account, then the buy that it paid.
    Database& db = Database::instance();
    const int checking = db.addAccount(QStringLiteral("Checking"), QString(), QString(), QStringLiteral("EUR"), QString());
    const int pea = db.addAccount(QStringLiteral("PEA"), QString(), QString(), QStringLiteral("EUR"), QString(),
                                  Data::AccountKind::Investment);
    Data::Transaction out;
    out.operationDate = QDate(2026, 6, 1);
    out.name = QStringLiteral("To the PEA");
    out.debit = 500.0;
    const int outId = db.addTransaction(checking, out);

    TransfersController dialog;
    dialog.begin();
    QVERIFY(!dialog.propose()); // nothing new
    Data::AssetOperation buy;
    buy.kind = Data::AssetOperationKind::Buy;
    buy.date = QDate(2026, 6, 2);
    buy.quantity = 3;
    buy.unitPrice = 162.0;
    const int asset = db.addInvestmentAsset(pea, QStringLiteral("ETF"), buy);
    QVERIFY(asset >= 0);
    QVERIFY(dialog.propose());
    QVariantMap pair = dialog.suggestions().first().toMap();
    QCOMPARE(pair.value(QStringLiteral("fromAccount")).toString(), QStringLiteral("Checking"));
    QCOMPARE(pair.value(QStringLiteral("toAccount")).toString(), QStringLiteral("PEA · ETF"));
    QVERIFY(!pair.value(QStringLiteral("exact")).toBool());
    QCOMPARE(dialog.confirmAll(), 0); // the amounts are not equal: one by one
    QVERIFY(dialog.confirm(0));
    QVERIFY(dialog.suggestions().isEmpty());
    QVERIFY(dialog.transfers().first().toMap().value(QStringLiteral("complete")).toBool());
    QCOMPARE(db.transactionsForAccount(checking).first().transferId, outId);
    const int buyId = db.allAssetTrades().first().operation.id;
    QCOMPARE(db.allAssetTrades().first().operation.transferId, outId);

    // An edit keeps the link. The cancel removes it on both sides.
    buy.id = buyId;
    buy.fees = 2.0;
    QVERIFY(db.updateAssetOperation(buy));
    QCOMPARE(db.allAssetTrades().first().operation.transferId, outId);
    QVERIFY(dialog.cancelTransfer(outId));
    QCOMPARE(db.allAssetTrades().first().operation.transferId, 0);
    QCOMPARE(db.transactionsForAccount(checking).first().transferId, Data::kNotATransfer);

    // The buy is removed: the transaction is to decide again.
    QVERIFY(db.confirmTransfer(transactionSide(outId), {Data::TransferSource::AssetOperation, buyId}));
    QVERIFY(db.removeAssetOperation(buyId));
    QCOMPARE(db.transactionsForAccount(checking).first().transferId, 0);
    // The transaction is removed: the buy has no link any more.
    const int again = db.addAssetTrade({-1, asset, QDate(2026, 6, 2), Data::AssetOperationKind::Buy, 3, 162.0, 0});
    QVERIFY(db.confirmTransfer(transactionSide(outId), {Data::TransferSource::AssetOperation, again}));
    QVERIFY(db.removeTransaction(outId));
    QCOMPARE(db.allAssetTrades().first().operation.transferId, 0);
    // The other order: the buy is there, the debit comes after it.
    dialog.begin();
    QVERIFY(db.insertTransactions(checking, {out}));
    QVERIFY(dialog.propose());
    QVERIFY(dialog.refuse(0));
    QVERIFY(!dialog.propose());
    QVERIFY(!db.confirmTransfer({Data::TransferSource::AssetOperation, again}, {Data::TransferSource::AssetOperation, again}));
}

void DbWriteTest::roundUpsAreApartFromTheTransfers()
{
    // Six payments of 9.60 with their round-ups, saved before the app knew them,
    // and the credits of the other account.
    Database& db = Database::instance();
    const int checking = db.addAccount(QStringLiteral("Checking"), QString(), QString(), QStringLiteral("EUR"), QString());
    const int livret = db.addAccount(QStringLiteral("Livret A"), QString(), QString(), QStringLiteral("EUR"), QString(),
                                     Data::AccountKind::Savings);
    for (int i = 0; i < 6; ++i) {
        Data::Transaction row;
        row.operationDate = QDate(2026, 3, 1).addDays(i * 5);
        row.debit = 9.6;
        QVERIFY(db.addTransaction(checking, row) >= 0);
        row.debit = 0.4;
        QVERIFY(db.addTransaction(checking, row) >= 0);
        row.debit = 0.0;
        row.credit = 0.4;
        QVERIFY(db.addTransaction(livret, row) >= 0);
    }
    TransfersController page;
    page.refresh();
    QCOMPARE(page.suggestions().size(), qsizetype(6)); // not marked yet: ordinary pairs
    QCOMPARE(page.roundUps().size(), qsizetype(1));
    QCOMPARE(page.roundUps().first().toMap().value(QStringLiteral("foundCount")).toInt(), 6);
    QVERIFY(page.markRoundUps(checking));
    QVERIFY(page.suggestions().isEmpty());
    QVERIFY(page.transfers().isEmpty());
    QCOMPARE(page.roundUpPairCount(), 6);
    QVERIFY(page.linkRoundUps());
    QCOMPARE(page.roundUpPairCount(), 0);
    QVERIFY(page.transfers().isEmpty());
    const QVariantMap card = page.roundUps().first().toMap();
    QCOMPARE(page.roundUps().size(), qsizetype(1));
    QCOMPARE(card.value(QStringLiteral("savedCount")).toInt(), 6);
    QCOMPARE(card.value(QStringLiteral("foundCount")).toInt(), 0);
}

void DbWriteTest::startingBalanceOfASavingsAccount()
{
    Database& db = Database::instance();
    const int checking = db.addAccount(QStringLiteral("Checking"), QString(), QString(), QStringLiteral("EUR"), QString());
    const int livret = db.addAccount(QStringLiteral("Livret A"), QString(), QString(), QStringLiteral("EUR"), QString(),
                                     Data::AccountKind::Savings);
    SavingsAccountController page;
    page.setAccountId(livret);
    const auto first = [&page]() { return page.operations().first().toMap(); };
    const auto save = [&](int id, const QString& kind, bool transfer) {
        return page.saveOperation(id, kind, QStringLiteral("2026-01-02"), QStringLiteral("9000"), QString(), QString(),
                                  QString(), transfer);
    };
    // Typed as a transfer with no other side, as before this kind.
    QVERIFY(save(-1, QStringLiteral("deposit"), true));
    const int id = first().value(QStringLiteral("id")).toInt();
    TransfersController transfers;
    transfers.refresh();
    QVERIFY(transfers.transfers().first().toMap().value(QStringLiteral("canStart")).toBool());
    QVERIFY(transfers.markStartingBalance(id));
    QVERIFY(transfers.transfers().isEmpty());
    page.reload();
    QCOMPARE(first().value(QStringLiteral("kind")).toString(), QStringLiteral("starting"));
    QVERIFY(!first().value(QStringLiteral("internalTransfer")).toBool());

    // A debit of the same amount on another account is not its other side.
    Data::Transaction out;
    out.operationDate = QDate(2026, 1, 2);
    out.debit = 9000.0;
    const int outId = db.addTransaction(checking, out);
    QVERIFY(!transfers.propose());
    QVERIFY(!db.setStartingBalance(outId, true)); // a debit

    // Back to a deposit in the form: not decided, so the pair shows.
    QVERIFY(save(id, QStringLiteral("deposit"), false));
    QCOMPARE(db.transactionsForAccount(livret).first().transferId, 0);
    QVERIFY(transfers.propose());
    QVERIFY(transfers.confirm(0));
    // A linked row becomes a starting balance: its other side is to decide.
    QVERIFY(save(id, QStringLiteral("starting"), false));
    QCOMPARE(db.transactionsForAccount(checking).first().transferId, 0);
    QCOMPARE(db.transactionsForAccount(livret).first().transferId, Data::kStartingBalance);
    // Added directly.
    QVERIFY(page.removeOperation(id));
    QVERIFY(save(-1, QStringLiteral("starting"), false));
    QCOMPARE(db.transactionsForAccount(livret).first().transferId, Data::kStartingBalance);
}

void DbWriteTest::removedTransferReopensItsOtherSide()
{
    Database& db = Database::instance();
    const int checking = db.addAccount(QStringLiteral("Checking"), QString(), QString(), QStringLiteral("EUR"), QString());
    const int livret = db.addAccount(QStringLiteral("Livret A"), QString(), QString(), QStringLiteral("EUR"), QString(),
                                     Data::AccountKind::Savings);
    Data::Transaction out;
    out.operationDate = QDate(2026, 5, 4);
    out.name = QStringLiteral("To savings");
    out.debit = 40.0;
    Data::Transaction in = out;
    in.debit = 0.0;
    in.credit = 40.0;
    const int outId = db.addTransaction(checking, out);
    const int inId = db.addTransaction(livret, in);
    QVERIFY(outId >= 0 && inId >= 0);
    QVERIFY(db.confirmTransfer(transactionSide(outId), transactionSide(inId)));
    QVERIFY(db.removeTransaction(inId));
    QCOMPARE(db.transactionCountForAccount(livret), 0);
    QCOMPARE(db.transactionsForAccount(checking).first().transferId, 0); // to decide again
    QVERIFY(!db.removeTransaction(inId));

    // Marked as a transfer on its own when it is added.
    in.transferId = 1;
    const int alone = db.addTransaction(livret, in);
    QCOMPARE(db.transactionsForAccount(livret).first().transferId, alone);
}

QTEST_GUILESS_MAIN(DbWriteTest)
#include "db_write_test.moc"

