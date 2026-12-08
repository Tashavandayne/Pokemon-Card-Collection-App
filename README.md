# Pokémon Card Collection App

This is my Computer Science capstone project at SUNY Polytechnic Institute. As a Pokémon card collector, I wanted a way to organize my collection in digital binders and see which cards I own or still need.

## What the app does

- Search the TCGdex API for real Pokémon cards and see different printings, artwork, sets, and rarities when available.
- Browse the latest sets from the home page.
- Choose a card’s condition and save that printing to a digital binder.
- Open **My Binders** to view saved binders or **My Cards** to see owned cards.
- Save binder membership, card conditions, and quantities in MySQL.

## Capstone demos

| Demo | What I built |
| --- | --- |
| Demo 1 | A locally running web app with a digital binder layout and basic controls to manually manage cards. |
| Demo 2 | A MySQL database to save binders, cards, conditions, and quantities. |
| Demo 3 | TCGdex integration for real card search and a deployment on a Windows Server instance in Amazon EC2. |

## Technology used

- **Frontend:** HTML, CSS, and JavaScript
- **Backend:** C++17 and cpp-httplib
- **Database:** MySQL Server 8.0
- **Card data:** TCGdex, requested from the C++ server through WinHTTP
- **Hosting:** Amazon EC2 running Windows Server 2025

## Running the app locally

### Set up MySQL

For a fresh database, run `capstone.sql` first. It creates the `capstone` database, the tables, and starter data. Then run `import_card_to_binder.sql` to create the stored procedure the app uses to save cards from TCGdex to a binder.

The Demo 3 build requires both scripts. If you only load `capstone.sql`, the homepage and search can still work, but saving an API card to a binder can fail. The procedure script was installed separately on EC2 and is currently needed alongside the files in the repository.

### Build and start

Open PowerShell in the project folder on Windows. You’ll need MinGW-w64 with `g++` on your PATH and MySQL Server 8.0 running locally. Adjust the MySQL paths if your installation is in a different folder.

```powershell
$mysql = 'C:\Program Files\MySQL\MySQL Server 8.0'
$env:Path = "$mysql\bin;$mysql\lib;$env:Path"

g++ -std=c++17 -D_WIN32_WINNT=0x0A00 -I "$mysql\include" main.cpp .\libmysql.dll -o capstone.exe -pthread -lws2_32 -lcrypt32 -lwinhttp

$env:CAPSTONE_DB_PASSWORD = [System.Net.NetworkCredential]::new('', (Read-Host 'MySQL root password' -AsSecureString)).Password
.\capstone.exe
```

Keep PowerShell open while using the app. Open [http://127.0.0.1:8080](http://127.0.0.1:8080) in your browser.

## AWS deployment

For Demo 3, I deployed the C++ server, web files, and MySQL database to a Windows EC2 instance. The local source uses `127.0.0.1:8080`. For the EC2 build, I changed the listening address to `0.0.0.0:8080` so I could open the app from my laptop’s browser. I configured Windows Firewall and the EC2 security group to allow the demo traffic on port 8080, with the EC2 rule limited to my IP address.

## Demo walkthrough

1. Open the app and search for **Pikachu**.
2. Choose a printing with an image and open **Card Details**.
3. Choose a binder and condition, then click **Save to binder**.
4. Open **My Binders**, select the same binder, and refresh the page to show that the card is still there.

## Author

Tasha Van Dayne  
Computer Science capstone project, SUNY Polytechnic Institute

This is a student project. Pokémon names and card artwork belong to their respective owners.