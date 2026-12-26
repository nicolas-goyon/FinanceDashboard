"""Fills a Finance Dashboard database with a year of sample data for the
screenshots of snap.py: 6 accounts (2 checking, 2 livrets, a PEA and an
assurance vie), 9 categories, ~240 transactions, balance checkpoints and the
assets of the 2 investment accounts. Long names on purpose, to show the text
that does not fit.

    python3 seed.py <finance_dashboard.db>

It first removes every account, transaction, category and asset of the file:
use it on the sandbox database of snap.py only.
"""
import sqlite3, sys, random, datetime as dt
random.seed(42)
db = sqlite3.connect(sys.argv[1]); c = db.cursor()
for t in ["accounts","transactions","categories","subcategories","investment_assets","asset_operations","account_balance_checkpoints","regular_operations"]: c.execute("delete from "+t)
cats = {"Income":("#a6e3a1",["Salary","Bonus"]),"Housing":("#b4befe",["Rent","Charges"]),
 "Groceries":("#94e2d5",["Supermarket","Bakery"]),"Utilities":("#f9e2af",["Electricity","Internet"]),
 "Subscriptions":("#f5c2e7",["Streaming","Software and cloud"]),"Transport":("#89dceb",["Public transit","Fuel"]),
 "Health":("#f38ba8",["Pharmacy"]),"Transfers":("#89b4fa",["To my savings"]),"Leisure":("#cba6f7",["Restaurants","Travel and holidays abroad"])}
for n,(col,subs) in cats.items():
    c.execute("insert or ignore into categories(name,color) values(?,?)",(n,col)); cid=c.lastrowid
    for s in subs: c.execute("insert or ignore into subcategories(category_id,name,color) values(?,?,?)",(cid,s,col))
# The kind of each account (accounts.kind) puts it in its group of the net
# worth: day-to-day, savings or investments.
accts=[("Compte courant Banque Populaire principal","CCP","Day-to-day","current"),("Livret A","Livret A","Savings","savings"),
 ("LDDS","LDDS","Urgent savings","savings"),("PEA Boursorama","PEA","Investments","investment"),
 ("Assurance Vie Linxea Spirit 2","Assurance Vie","Investments","investment"),("Compte joint","CCP","Day-to-day","current")]
ids={}
for n,t,cat,kind in accts:
    c.execute("insert into accounts(name,type,category,kind) values(?,?,?,?)",(n,t,cat,kind)); ids[n]=c.lastrowid
ccp=ids[accts[0][0]]; bal=2500.0
d=dt.date(2025,12,1); fp=0
spend=[("CARTE X1234 CARREFOUR MARKET PARIS 11 ROQUETTE","Groceries","Supermarket",(20,140)),
 ("PRLV SEPA EDF CLIENTS PARTICULIERS","Utilities","Electricity",(60,90)),
 ("CARTE NETFLIX.COM","Subscriptions","Streaming",(13,14)),("NAVIGO ANNUEL RATP","Transport","Public transit",(86,87)),
 ("CARTE PHARMACIE DU MARCHE","Health","Pharmacy",(5,40)),("CARTE LE PETIT BISTROT DU COIN DE LA RUE","Leisure","Restaurants",(18,70)),
 ("CARTE BOULANGERIE","Groceries","Bakery",(2,9))]
while d<=dt.date(2026,12,15):
    rows=[]
    if d.day==1: rows.append(("VIR SALAIRE ACME CORP",0,2850.0,"Income","Salary")); rows.append(("PRLV LOYER SCI DU PARC",980.0,0,"Housing","Rent"))
    if random.random()<0.5:
        n,cat,sub,(a,b)=random.choice(spend); rows.append((n,round(random.uniform(a,b),2),0,cat,sub))
    # The page "Regular Operations": a subscription that moves with the weekends
    # and whose price goes up, a phone, and a yearly insurance.
    due=d.weekday()<5
    if due and (d.day==10 or (d.weekday()==0 and d.day in (11,12))): rows.append(("PRLV SPOTIFY",10.99 if d<dt.date(2026,6,1) else 12.14,0,"Subscriptions","Streaming"))
    if due and (d.day==20 or (d.weekday()==0 and d.day in (21,22))): rows.append(("PRLV SEPA ORANGE MOBILE",16.99,0,"Utilities","Internet"))
    if d in (dt.date(2025,12,8),dt.date(2026,12,9)): rows.append(("PRLV MAIF ASSURANCE HABITATION",184.0 if d.year==2025 else 193.2,0,"Housing","Charges"))
    if d.day==5 and d<dt.date(2026,7,1): rows.append(("CARTE BASIC FIT",24.99,0,"Subscriptions",""))
    if d.day==5: rows.append(("VIR VERS LIVRET A",300.0,0,"Transfers","To my savings") if d.month<6 else ("VIR VERS LIVRET A",300.0,0,"",""))
    for n,deb,cre,cat,sub in rows:
        bal=round(bal-deb+cre,2); fp+=1
        c.execute("insert into transactions(account_id,confirmation_date,operation_date,name,description,debit,credit,balance_after,category,subcategory,fingerprint) values(?,?,?,?,?,?,?,?,?,?,?)",
          (ccp,d.isoformat(),d.isoformat(),n,n+" REF 0001",deb,cre,bal,cat,sub,"fp%d"%fp))
    d+=dt.timedelta(days=1)
la=ids["Livret A"]; b=5000
for m in range(13):
    y,mo=2025+(11+m)//12,(11+m)%12+1; b+=300; fp+=1
    c.execute("insert into transactions(account_id,confirmation_date,operation_date,name,debit,credit,balance_after,fingerprint) values(?,?,?,?,0,300,?,?)",(la,"%d-%02d-05"%(y,mo),"%d-%02d-05"%(y,mo),"VIR DEPUIS COMPTE COURANT",b,"fp%d"%fp))
# The rates of the savings accounts, and a ceiling of the user.
for since,pct in [("2025-08-01",1.7),("2026-02-01",1.5),("2026-08-01",1.7)]:
    c.execute("insert into savings_rates(account_id,since,percent) values(?,?,?)",(la,since,pct))
c.execute("insert into savings_rates(account_id,since,percent) values(?,?,?)",(ids["LDDS"],"2026-01-01",1.5))
c.execute("update accounts set ceiling_cents=900000 where id=?",(ids["LDDS"],))
# The joint account: money received each month, marked as an internal transfer,
# then its spending. Some rows have no category.
cj=ids["Compte joint"]; b=400.0
for m in range(13):
    y,mo=2025+(11+m)//12,(11+m)%12+1
    for day,n,deb,cre,cat,sub in [(3,"VIR COMMUN",0,600.0,"",""),(6,"PRLV SEPA FREE TELECOM",39.99,0,"Utilities","Internet"),
      (9,"CARTE BIOCOOP CROIX ROUSSE",round(random.uniform(80,240),2),0,"Groceries","Supermarket"),(11,"CARTE SNCF CONNECT",round(random.uniform(20,160),2),0,"","")]:
        b=round(b-deb+cre,2); fp+=1; iso="%d-%02d-%02d"%(y,mo,day)
        c.execute("insert into transactions(account_id,confirmation_date,operation_date,name,description,debit,credit,balance_after,category,subcategory,fingerprint) values(?,?,?,?,?,?,?,?,?,?,?)",(cj,iso,iso,n,n,deb,cre,b,cat,sub,"fp%d"%fp))
        if cre: c.execute("update transactions set transfer_id=id where id=?",(c.lastrowid,))
# The page "Regular Operations": three confirmed ones, one that has stopped, and
# the others stay suggestions. The pattern is the merchant key of the app.
for name,pattern,credit,cents,day,months,kind in [("Spotify","SPOTIFY",0,1214,"2026-12-10",1,"subscription"),("Loyer","LOYER SCI PARC",0,98000,"2026-12-01",1,"bill"),
  ("Assurance habitation MAIF","MAIF ASSURANCE HABITATION",0,19320,"2026-12-09",12,"bill"),("Salaire","SALAIRE ACME CORP",1,285000,"2026-12-01",1,"income"),
  ("Salle de sport","BASIC FIT",0,2499,"2026-06-05",1,"subscription")]:
    c.execute("insert into regular_operations(account_id,name,pattern,credit,amount_cents,date,period_months,kind) values(?,?,?,?,?,?,?,?)",(ccp,name,pattern,credit,cents,day,months,kind))
c.execute("insert into account_balance_checkpoints(account_id,date,balance) values(?,?,?)",(ids["LDDS"],"2026-01-01",8000))
c.execute("insert into account_balance_checkpoints(account_id,date,balance) values(?,?,?)",(ids["LDDS"],"2026-12-01",8400))
for acc,assets in [("PEA Boursorama",[("Amundi MSCI World UCITS ETF Acc (CW8)","ETF"),("Air Liquide","Stocks"),("TotalEnergies","Stocks")]),("Assurance Vie Linxea Spirit 2",[("Fonds euros Suravenir Rendement 2","Euro fund")])]:
    for an,acat in assets:
        c.execute("insert into investment_assets(account_id,name,category) values(?,?,?)",(ids[acc],an,acat)); aid=c.lastrowid
        p=random.uniform(50,500)
        c.execute("insert into asset_operations(asset_id,date,kind,quantity,unit_price,fees) values(?,?,?,?,?,?)",(aid,"2026-01-10","buy",10,p,1.99))
        for mo in range(2,13):
            p*=random.uniform(0.95,1.07)
            c.execute("insert into asset_operations(asset_id,date,kind,quantity,unit_price) values(?,?,?,?,?)",(aid,"2026-%02d-01"%mo,"price",0,round(p,2)))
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
