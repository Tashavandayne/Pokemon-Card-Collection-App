# Pokémon Card Collection App

This is my Computer Science capstone project at SUNY Polytechnic Institute. I am building an app to help Pokémon collectors organize their cards into digital binders and keep track of what they have and what they still need.

As a Pokémon card collector, I wanted a way to see my collection in a binder layout, including cards I am missing. My goal is to eventually make the app available online through AWS.

## Cycle 2 / Demo 2

The app uses a local C++ web server and a MySQL database. MySQL stores the card catalog, saved binders, which cards belong to each binder, and the quantities I own by condition.

- Home displays the full local card catalog. The search box filters the current grid by Pokémon name.
- **My Binders** lists saved binders. Opening a binder displays its saved cards.
- **Add to binder** links an existing catalog card to the open binder. **Remove from binder** removes that link and keeps the card and its owned copies in the collection.
- A card with an owned quantity above zero appears in color. A card with zero owned copies appears in grayscale.
- Clicking a card image opens **Card Details**. Set and rarity come from the catalog and are read-only. The condition dropdown lets me change the condition of a group of owned copies and save it to MySQL.
- I verified that binder additions, binder removals, condition changes, and quantity changes survived restarting the C++ server.

## Project files

| File or folder | Purpose |
| --- | --- |
| `main.cpp` | C++ web server, API routes, and MySQL queries |
| `httplib.h` | cpp-httplib header used by the web server |
| `libmysql.dll` | MySQL client library used by the Windows build |
| `capstone.sql` | Creates the database tables and loads the starter binder and cards |
| `index.html` | Main page and Card Details dialog |
| `style.css` | Binder layout, card styling, and ownership colors |
| `script.js` | Renders cards and connects browser controls to the server |
| `images/` | Local card images |

## Running the app locally

My development setup uses Windows, PowerShell, MinGW-w64, MySQL Server 8.0, MySQL Workbench, and Visual Studio Code. The app connects to MySQL at `127.0.0.1:3306` using the local `root` account and the `capstone` database.

### Set up MySQL

1. Start MySQL Server and connect in MySQL Workbench.
2. For a fresh setup, open and run `capstone.sql` once. It creates the `capstone` database, the starter binder, and five card entries with sample quantities.
3. If you already have the Demo 2 `capstone` database, use it as-is. The setup script expects the database name to be available.

### Build and start the server

Open PowerShell in the project folder. Keep `httplib.h`, `libmysql.dll`, and the web files in that folder. The paths below match my installation. Adjust them if MySQL or MinGW-w64 is installed elsewhere.

```powershell
$env:Path = 'C:\Program Files\MySQL\MySQL Server 8.0\bin;C:\mingw64\bin;' + $env:Path
g++ -std=c++17 -D_WIN32_WINNT=0x0A00 -I "C:\Program Files\MySQL\MySQL Server 8.0\include" main.cpp .\libmysql.dll -o capstone.exe -pthread -lws2_32 -lcrypt32
```

Set the database password and start the executable in the same terminal. PowerShell prompts for the password locally.

```powershell
$env:CAPSTONE_DB_PASSWORD = [System.Net.NetworkCredential]::new('', (Read-Host 'MySQL password' -AsSecureString)).Password
.\capstone.exe
```

Keep the terminal open and visit [the local app](http://127.0.0.1:8080/). Use this address so the browser can send requests to the C++ server. Press **Ctrl+C** in the server terminal to stop it. If you change `main.cpp`, stop the server before rebuilding.

## Demo walkthrough

1. Open the app and use **Search cards** to find a Pokémon.
2. Click **My Binders**, then **My Pokemon Binder**. Remove a starter card and reopen the binder to check that it is gone. Select that card in **Card to add** and click **Add to binder** to restore it.
3. Click Charizard’s image to see its set, rarity, and saved condition. Choose a different condition and click **Save**.
4. Close Card Details, change Charizard’s quantity using the number box, and press **Tab**. Reopen Card Details to verify that the new quantity appears under the saved condition.
5. Stop and restart the server. Refresh the browser, reopen the binder, and check the saved membership, condition, and quantity.

The top **Add Card** form creates a new catalog entry from a typed Pokémon name. To place a card that already exists into a binder, use **Add to binder** inside the saved binder.

## Current limitations

- The app uses a small local catalog and image files named after Pokémon, such as `Charizard.png`. The Add Card form does not download artwork or identify specific printings.
- The condition dropdown changes the condition of an entire group of copies. The grid’s quantity field supports cards with one owned condition group. Splitting copies across multiple conditions is planned for Demo 3.
- The database has tables for decks and the wishlist. Their browser controls are still planned.
- The app currently runs locally. AWS deployment is planned for Demo 3.

## Development plan

| Cycle | Goal |
| --- | --- |
| Cycle 1 / Demo 1 | Build the local app, binder layout, and basic collection controls |
| Cycle 2 / Demo 2 | Save collection and binder changes in MySQL and expand the card details |
| Cycle 3 / Demo 3 | Deploy to AWS and improve collection management, including splitting copies across conditions |

## Author

Tasha Van Dayne  
Computer Science capstone project, SUNY Polytechnic Institute

This is a student project and is not affiliated with or endorsed by The Pokémon Company. Pokémon names and card artwork belong to their respective owners.