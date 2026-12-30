"""Fills a Finance Dashboard database with two years of sample data for the
screenshots of snap.py: 4 accounts (2 savings accounts, a PEA and an assurance
vie), their operations, their valuations and the assets of the 2 investment
accounts, and 1 current account of an older version, that no page shows. Long
names on purpose, to show the text that does not fit.

    python3 seed.py <finance_dashboard.db>

It first removes every account, transaction, category and asset of the file:
use it on the sandbox database of snap.py only.
"""
import sqlite3, sys, random, datetime as dt
random.seed(42)
db = sqlite3.connect(sys.argv[1]); c = db.cursor()
for t in ["accounts","transactions","categories","subcategories","investment_assets","asset_operations","account_balance_checkpoints","regular_operations"]: c.execute("delete from "+t)
# The kind of each account (accounts.kind) puts it in its group of the net
# worth: savings or investments. The app keeps a current account of an older
# version, and shows it nowhere.
accts=[("Compte courant Banque Populaire principal","CCP","Day-to-day","current"),("Livret A","Livret A","Savings","savings"),
 ("LDDS","LDDS","Urgent savings","savings"),("PEA Boursorama","PEA","Investments","investment"),
 ("Assurance Vie Linxea Spirit 2","Assurance Vie","Investments","investment")]
ids={}
for n,t,cat,kind in accts:
    c.execute("insert into accounts(name,type,category,kind) values(?,?,?,?)",(n,t,cat,kind)); ids[n]=c.lastrowid
fp=1
c.execute("insert into transactions(account_id,confirmation_date,operation_date,name,debit,credit,balance_after,fingerprint) values(?,?,?,?,980,0,2500,?)",(ids[accts[0][0]],"2026-12-01","2026-12-01","PRLV LOYER SCI DU PARC","fp1"))
la=ids["Livret A"]; b=1400
for m in range(25):
    y,mo=2024+(11+m)//12,(11+m)%12+1; b+=300; fp+=1
    c.execute("insert into transactions(account_id,confirmation_date,operation_date,name,debit,credit,balance_after,fingerprint) values(?,?,?,?,0,300,?,?)",(la,"%d-%02d-05"%(y,mo),"%d-%02d-05"%(y,mo),"Versement mensuel",b,"fp%d"%fp))
# The rates of the savings accounts, and a ceiling of the user.
for since,pct in [("2025-08-01",1.7),("2026-02-01",1.5),("2026-08-01",1.7)]:
    c.execute("insert into savings_rates(account_id,since,percent) values(?,?,?)",(la,since,pct))
c.execute("insert into savings_rates(account_id,since,percent) values(?,?,?)",(ids["LDDS"],"2026-01-01",1.5))
c.execute("update accounts set ceiling_cents=900000 where id=?",(ids["LDDS"],))
c.execute("insert into account_balance_checkpoints(account_id,date,balance) values(?,?,?)",(ids["LDDS"],"2024-12-31",7600))
c.execute("insert into account_balance_checkpoints(account_id,date,balance) values(?,?,?)",(ids["LDDS"],"2026-01-01",8000))
c.execute("insert into account_balance_checkpoints(account_id,date,balance) values(?,?,?)",(ids["LDDS"],"2026-12-01",8400))
for acc,assets in [("PEA Boursorama",[("Amundi MSCI World UCITS ETF Acc (CW8)","ETF"),("Air Liquide","Stocks"),("TotalEnergies","Stocks")]),("Assurance Vie Linxea Spirit 2",[("Fonds euros Suravenir Rendement 2","Euro fund")])]:
    for an,acat in assets:
        c.execute("insert into investment_assets(account_id,name,category) values(?,?,?)",(ids[acc],an,acat)); aid=c.lastrowid
        p=random.uniform(50,500)
        c.execute("insert into asset_operations(asset_id,date,kind,quantity,unit_price,fees) values(?,?,?,?,?,?)",(aid,"2024-12-10","buy",10,p,1.99))
        # Two years: each page compares this year with the year before.
        for y,mo in [(y,mo) for y in (2025,2026) for mo in range(1,13)]:
            p*=random.uniform(0.95,1.07)
            c.execute("insert into asset_operations(asset_id,date,kind,quantity,unit_price) values(?,?,?,?,?)",(aid,"%d-%02d-01"%(y,mo),"price",0,round(p,2)))
        c.execute("insert into asset_operations(asset_id,date,kind,quantity,unit_price,fees) values(?,?,?,?,?,?)",(aid,"2026-06-15","buy",5,round(p,2),1.99))
# The page "Asset Allocation": the location, the sector and the risk currency
# (models/AssetProfile.h). One line stays to classify.
profiles={"Amundi MSCI World UCITS ETF Acc (CW8)":("world","diversified","several"),"Air Liquide":("france","materials","EUR"),"TotalEnergies":("france","energy","EUR")}
for an,acat,price,cost,profile in [("PayPal","Stocks",412.0,560.0,("united_states","financial","USD")),("ETF S&P 500","ETF",1380.0,1100.0,("united_states","diversified","USD")),
  ("Nestlé","Stocks",655.0,700.0,("europe","consumer_defensive","CHF")),("Gold","Metals",890.0,700.0,("none","none","none")),("Bitcoin","Crypto",310.0,420.0,("none","none","none"))]:
    c.execute("insert into investment_assets(account_id,name,category) values(?,?,?)",(ids["Assurance Vie Linxea Spirit 2"],an,acat)); aid=c.lastrowid
    c.execute("insert into asset_operations(asset_id,date,kind,quantity,unit_price,fees) values(?,?,?,?,?,?)",(aid,"2026-02-10","buy",1,cost,0))
    c.execute("insert into asset_operations(asset_id,date,kind,quantity,unit_price) values(?,?,?,?,?)",(aid,"2026-12-01","price",0,price))
    profiles[an]=profile
for an,profile in profiles.items():
    c.execute("update investment_assets set region=?,sector=?,risk_currency=? where name=?",(*profile,an))
db.commit(); print("seeded", fp, "transactions")
