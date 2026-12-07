#include <iostream>
#include <string>
#include <vector>
#include <cctype>
#include <cstdlib>

#include "httplib.h"
#include <mysql.h>
#include <memory>
#include <winhttp.h>

using namespace std;

struct Card {
    string pokemon;
    int quantity;
    string setName;
    string cardNumber;
    string version;
    int cardId = 0; // Store the card's MySQL ID.
    string imageUrlJson = "null"; // Store the image URL as a JSON value.
};

int main() {
    vector<Card> cards;

    // Use the same password and connection settings as mysql_test.cpp.
    const char* password = std::getenv("CAPSTONE_DB_PASSWORD");
    if (password == nullptr) {
        cerr << "CAPSTONE_DB_PASSWORD is not set.\n";
        return 1;
    }

    MYSQL* db = mysql_init(nullptr);
    if (db == nullptr) {
        cerr << "Could not initialize MySQL.\n";
        return 1;
    }

    if (!mysql_real_connect(db, "127.0.0.1", "root", password,
                            "capstone", 3306, nullptr, 0)) {
        cerr << "MySQL connection failed: " << mysql_error(db) << '\n';
        mysql_close(db);
        return 1;
    }

    // Load each card's name, quantity, and ID.
    const char* loadCardsSql =
        "SELECT c.pokemon_name, COALESCE(SUM(o.quantity), 0), c.card_id, "
        "COALESCE(JSON_QUOTE(c.image_url), 'null') "
        "FROM cards AS c "
        "LEFT JOIN collection AS o ON o.card_id = c.card_id "
        "GROUP BY c.card_id, c.pokemon_name "
        "ORDER BY c.card_id";   

    if (mysql_query(db, loadCardsSql) != 0) {
        cerr << "Could not load cards: " << mysql_error(db) << '\n';
        mysql_close(db);
        return 1;
    }

    MYSQL_RES* result = mysql_store_result(db);
    if (result == nullptr) {
        cerr << "Could not read card results: " << mysql_error(db) << '\n';
        mysql_close(db);
        return 1;
    }

    while (MYSQL_ROW row = mysql_fetch_row(result)) {
        if (row[0] != nullptr) {

            // Read the quantity from the second SQL column.
        int quantity = stoi(row[1]);
        cards.push_back({row[0], quantity, "", "", "", stoi(row[2]), row[3]});
        }
    }

    mysql_free_result(result);
    mysql_close(db);

    cout << "Loaded " << cards.size() << " card(s) from MySQL.\n";
    
    httplib::Server server;

    // Fetch JSON from the fixed TCGdex host for our catalog routes.
    const auto fetchCatalog = [](const wstring& path, httplib::Response& response) {

        // Close each Windows HTTP handle automatically when the route finishes.
        using HttpHandle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;
        HttpHandle session(
            WinHttpOpen(L"Pokemon Binder", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0),
            WinHttpCloseHandle
        );

        if (!session) {
            response.status = 502;
            response.set_content("Could not start the catalog connection.", "text/plain");
            return;
        }

        WinHttpSetTimeouts(session.get(), 3000, 3000, 5000, 5000);

        HttpHandle connection(
            WinHttpConnect(session.get(), L"api.tcgdex.net", INTERNET_DEFAULT_HTTPS_PORT, 0), WinHttpCloseHandle
        );
        HttpHandle catalogRequest(
            connection ? WinHttpOpenRequest(connection.get(), L"GET", path.c_str(), nullptr, 
                                            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE | 
                                            WINHTTP_FLAG_ESCAPE_DISABLE) : nullptr,
                                            WinHttpCloseHandle
        );

        if (!catalogRequest ||
            !WinHttpSendRequest(catalogRequest.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, 
            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(catalogRequest.get(), nullptr)) {

            response.status = 502;
            response.set_content("Could not reach TCGdex.", "text/plain");
            return;
        }

        // Check the catalog's status before sending its response to the browser.
        DWORD status = 0;
        DWORD statusSize = sizeof(status);

        if (!WinHttpQueryHeaders(catalogRequest.get(),
                                 WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                 WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize,
                                 WINHTTP_NO_HEADER_INDEX) || status != 200) {
            response.status = 502;
            response.set_content("TCGdex did not return search results.", "text/plain");
            return;
        }

        // Read the response in chunks and return it as JSON.
        string body;
        char buffer[4096];
        while (true) {
            DWORD bytesRead = 0;
            if (!WinHttpReadData(catalogRequest.get(), buffer, sizeof(buffer), &bytesRead) ||
                body.size() + bytesRead > 2 * 1024 * 1024) {
                response.status = 502;
                response.set_content("Could not read the catalog response.", "text/plain");
                return;
            }
            if (bytesRead == 0) {
                break;
            }
            body.append(buffer, bytesRead);
        }

        response.set_content(body, "application/json");
    };

    // Search for cards by name.
    server.Get("/api/catalog/search", [fetchCatalog](const httplib::Request& request, httplib::Response& response) {
        const string name = request.get_param_value("name");
        if (name.empty() || name.size() > 100) {
            response.status = 400;
            response.set_content("Enter a card name up to 100 bytes.", "text/plain");
            return;
        }

        const string encodedName = httplib::encode_uri_component(name);
        fetchCatalog(L"/v2/en/cards?name=" + wstring(encodedName.begin(), encodedName.end()), response);
    });

    // Load details for one TCGdex printing through our server.
    server.Get("/api/catalog/card", [fetchCatalog](const httplib::Request& request, httplib::Response& response) {
        const string cardId = request.get_param_value("id");
        const string allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_";

        // Only allow card ID characters in the catalog path.
        if (cardId.empty() || cardId.size() > 100 ||
            cardId == "." || cardId == ".." ||
            cardId.find_first_not_of(allowed) != string::npos) {
            response.status = 400;
            response.set_content("Invalid card ID.", "text/plain");
            return;
        }

        fetchCatalog(L"/v2/en/cards/" + wstring(cardId.begin(), cardId.end()), response);
    });

    // Load English sets in release order, with the newest first.
    server.Get("/api/catalog/sets", [fetchCatalog](const httplib::Request&, httplib::Response& response) {
        fetchCatalog(L"/v2/en/sets?sort:field=releaseDate&sort:order=DESC", response);
    });

    // Load the card list for one set using its TCGdex ID.
    server.Get("/api/catalog/set", [fetchCatalog](const httplib::Request& request, httplib::Response& response) {
        const string setId = request.get_param_value("id");

        // Accept only the characters used in set IDs before building the URL.
        if (setId.empty() || setId.size() > 100 ||
            setId == "." || setId == ".." ||
            setId.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_") != string::npos) {
            response.status = 400;
            response.set_content("Invalid set ID.", "text/plain");
            return;
        }

        fetchCatalog(L"/v2/en/sets/" + wstring(setId.begin(), setId.end()), response);
    });

    // Serve the index.html file when the root URL is accessed
    server.Get("/", [](const httplib::Request&, httplib::Response& response) {
        response.set_file_content("index.html", "text/html");
    });

    server.Get("/style.css", [](const httplib::Request&, httplib::Response& response) {
        response.set_file_content("style.css", "text/css");
    });

    server.set_mount_point("/images", "./images"); // Serve image files from the local images folder.

    // Mark a printing as unowned while keeping its binder links.
    server.Put("/api/collection/mark-unowned", [password](const httplib::Request& request, httplib::Response& response) {
        const string cardId = request.get_param_value("tcgdexId");

        // Accept only letters, numbers, dots, hyphens, and underscores.
        const string allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_";
        if (cardId.empty() || cardId.size() > 100 ||
            cardId.find_first_not_of(allowed) != string::npos) {
            response.status = 400;
            response.set_content("Invalid card ID.", "text/plain");
            return;
        }

        MYSQL* db = mysql_init(nullptr);
        if (!db) {
            response.status = 500;
            response.set_content("Could not initialize MySQL.", "text/plain");
            return;
        }

        if (!mysql_real_connect(db, "127.0.0.1", "root", password,
                                "capstone", 3306, nullptr, 0)) {
            mysql_close(db);
            response.status = 500;
            response.set_content("Could not connect to MySQL.", "text/plain");
            return;
        }

        // Clear the owned quantity for every condition of this printing.
        const string sql =
            "UPDATE collection AS owned "
            "JOIN cards AS c ON c.card_id = owned.card_id "
            "SET owned.quantity = 0 "
            "WHERE c.tcgdex_id = '" + cardId + "'";

        if (mysql_query(db, sql.c_str()) != 0) {
            cerr << "Could not clear card ownership: " << mysql_error(db) << '\n';
            mysql_close(db);
            response.status = 500;
            response.set_content("Could not mark the card as unowned.", "text/plain");
            return;
        }

        mysql_close(db);
        response.set_content("Card marked as unowned.", "text/plain");
    });

    // Return the TCGdex IDs of printings with at least one owned copy.
    server.Get("/api/collection/owned-ids", [password](const httplib::Request&, httplib::Response& response) {
        MYSQL* db = mysql_init(nullptr);
        if (!db) {
            response.status = 500;
            response.set_content("Could not initialize MySQL.", "text/plain");
            return;
        }

        if (!mysql_real_connect(db, "127.0.0.1", "root", password,
                                "capstone", 3306, nullptr, 0)) {
            mysql_close(db);
            response.status = 500;
            response.set_content("Could not connect to MySQL.", "text/plain");
            return;
        }

        // EXISTS counts a printing once even if it has several condition rows.
        const char* sql =
            "SELECT COALESCE(JSON_ARRAYAGG(c.tcgdex_id), JSON_ARRAY()) "
            "FROM cards AS c "
            "WHERE c.tcgdex_id IS NOT NULL AND EXISTS ("
            "    SELECT 1 FROM collection AS o "
            "    WHERE o.card_id = c.card_id AND o.quantity > 0"
            ")";

        MYSQL_RES* result = nullptr;
        if (mysql_query(db, sql) == 0) {
            result = mysql_store_result(db);
        }

        if (result) {
            MYSQL_ROW row = mysql_fetch_row(result);
            response.set_content(row && row[0] ? row[0] : "[]", "application/json");
            mysql_free_result(result);
        } else {
            cerr << "Could not load owned card IDs: " << mysql_error(db) << '\n';
            response.status = 500;
            response.set_content("Could not load owned cards.", "text/plain");
        }

        mysql_close(db);
    });

    // Run this code when the browser requests GET /api/binders.
    // Capture password so the handler can use the app's MySQL credentials.
    server.Get("/api/binders", [password](const httplib::Request&, httplib::Response& response) {

        // Create a MySQL handle for this request.
        MYSQL* db = mysql_init(nullptr);

        if (db == nullptr) {
            response.status = 500;
            return;
        }

        // Connect to the same capstone database you queried in Workbench.
        if (mysql_real_connect(db, "127.0.0.1", "root", password, "capstone", 3306, nullptr, 0) == nullptr) {
            cerr << "Could not connect to load binders: " << mysql_error(db) << '\n';
            mysql_close(db);
            response.status = 500;
            return;
        }

        // Use the query you tested. It returns one row containing a JSON list.
        const string sql =
            "SELECT COALESCE("
            "JSON_ARRAYAGG(JSON_OBJECT('binderId', binder_id, 'name', binder_name)), "
            "JSON_ARRAY()) "
            "FROM capstone.binders";

        // Run the query. Log any MySQL error in the server terminal.
        if (mysql_query(db, sql.c_str()) != 0) {
            cerr << "Could not load binders: " << mysql_error(db) << '\n';
            mysql_close(db);
            response.status = 500;
            return;
        }

        // Read the query result so we can send it to the browser.
        MYSQL_RES* result = mysql_store_result(db);
        if (result == nullptr) {
            mysql_close(db);
            response.status = 500;
            return;
        }

        // row[0] is the first cell, the same JSON list you saw in Workbench.
        MYSQL_ROW row = mysql_fetch_row(result);
        if (row != nullptr && row[0] != nullptr) {
            response.set_content(row[0], "application/json");
        } else {
            response.status = 500;
        }

        // Release the query result and close this request's connection.
        mysql_free_result(result);
        mysql_close(db);
    });

    // Create a new binder with the name entered by the user.
    server.Post("/api/binders", [password](const httplib::Request& request, httplib::Response& response) {
        string name = request.get_param_value("name");
        const auto first = name.find_first_not_of(" \t\r\n");

        if (first == string::npos) {
            response.status = 400;
            response.set_content("Enter a binder name.", "text/plain");
            return;
        }

        // Trim whitespace before checking the length and saving the name.
        name = name.substr(first, name.find_last_not_of(" \t\r\n") - first + 1);
        if (name.size() > 100) {
            response.status = 400;
            response.set_content("Binder names can be up to 100 bytes.", "text/plain");
            return;
        }

        MYSQL* db = mysql_init(nullptr);
        if (!db) {
            response.status = 500;
            response.set_content("Could not initialize MySQL.", "text/plain");
            return;
        }

        mysql_options(db, MYSQL_SET_CHARSET_NAME, "utf8mb4");
        if (!mysql_real_connect(db, "127.0.0.1", "root", password,
                                "capstone", 3306, nullptr, 0)) {
            cerr << "Could not connect to create binder: " << mysql_error(db) << '\n';
            mysql_close(db);
            response.status = 500;
            response.set_content("Could not connect to MySQL.", "text/plain");
            return;
        }

        // Pass the binder name as data so punctuation works in names.
        const string sql = "INSERT INTO binders (binder_name) VALUES (?)";
        MYSQL_STMT* statement = mysql_stmt_init(db);
        unsigned long nameLength = static_cast<unsigned long>(name.size());
        MYSQL_BIND parameter = {};
        parameter.buffer_type = MYSQL_TYPE_STRING;
        parameter.buffer = name.data();
        parameter.buffer_length = nameLength;
        parameter.length = &nameLength;

        const bool created = statement &&
            mysql_stmt_prepare(statement, sql.c_str(), static_cast<unsigned long>(sql.size())) == 0 &&
            mysql_stmt_bind_param(statement, &parameter) == 0 &&
            mysql_stmt_execute(statement) == 0;

        if (!created) {
            cerr << "Could not create binder: "
                 << (statement ? mysql_stmt_error(statement) : mysql_error(db)) << '\n';
        }

        if (statement) {
            mysql_stmt_close(statement);
        }
        mysql_close(db);

        if (!created) {
            response.status = 500;
            response.set_content("Could not create the binder.", "text/plain");
            return;
        }

        response.status = 201;
        response.set_content("Binder created.", "text/plain");
    });

    // Load the cards linked to the selected binder.
    server.Get(R"(/api/binders/([0-9]+)/cards)", [password](const httplib::Request& request, httplib::Response& response) {
        
        // The route accepts only digits for the binder ID.
        const string binderId = request.matches[1].str();

        MYSQL* db = mysql_init(nullptr);
        if (db == nullptr) {
            response.status = 500;
            return;
        }

        if (mysql_real_connect(db, "127.0.0.1", "root", password, "capstone", 3306, nullptr, 0) == nullptr) {
            cerr << "Could not connect to load binder cards: " << mysql_error(db) << '\n';
            mysql_close(db);
            response.status = 500;
            return;
        }

        // Return each linked card's ID, name, and total owned quantity.
        const string sql =
            "SELECT COALESCE("
            "JSON_ARRAYAGG(JSON_OBJECT("
            "'cardId', c.card_id, 'pokemon', c.pokemon_name, "
            "'imageUrl', c.image_url, " // Include the saved image URL in the binder grid.
            "'quantity', COALESCE(("
            "SELECT SUM(o.quantity) FROM capstone.collection AS o "
            "WHERE o.card_id = c.card_id"
            "), 0))), "
            "JSON_ARRAY()) "
            "FROM capstone.binder_cards AS bc "
            "JOIN capstone.cards AS c ON c.card_id = bc.card_id "
            "WHERE bc.binder_id = " + binderId;

        if (mysql_query(db, sql.c_str()) != 0) {
            cerr << "Could not load binder cards: " << mysql_error(db) << '\n';
            mysql_close(db);
            response.status = 500;
            return;
        }

        MYSQL_RES* result = mysql_store_result(db);
        if (result == nullptr) {
            mysql_close(db);
            response.status = 500;
            return;
        }

        MYSQL_ROW row = mysql_fetch_row(result);
        if (row != nullptr && row[0] != nullptr) {
            response.set_content(row[0], "application/json");
        } else {
            response.status = 500;
        }

        mysql_free_result(result);
        mysql_close(db);
    });


    // Add an existing catalog card to one binder.
    server.Put(R"(/api/binders/([0-9]+)/cards/([0-9]+))", [password](const httplib::Request& request, httplib::Response& response) {
        // The route accepts only digits for the binder and card IDs.
        const string binderId = request.matches[1].str();
        const string cardId = request.matches[2].str();

        MYSQL* db = mysql_init(nullptr);
        if (db == nullptr) {
            response.status = 500;
            return;
        }

        // Count an existing link as a successful request.
        if (!mysql_real_connect(db, "127.0.0.1", "root", password, "capstone", 3306, nullptr, CLIENT_FOUND_ROWS)) {
            cerr << "Could not connect to add binder card: " << mysql_error(db) << '\n';
            mysql_close(db);
            response.status = 500;
            return;
        }

        // Create the link only if both records exist. Keep one link per card and binder.
        const string sql =
            "INSERT INTO binder_cards (binder_id, card_id) "
            "SELECT b.binder_id, c.card_id FROM binders AS b CROSS JOIN cards AS c "
            "WHERE b.binder_id = " + binderId + " AND c.card_id = " + cardId +
            " ON DUPLICATE KEY UPDATE card_id = binder_cards.card_id";

        if (mysql_query(db, sql.c_str()) != 0) {
            cerr << "Could not add binder card: " << mysql_error(db) << '\n';
            mysql_close(db);
            response.status = 500;
            return;
        }

        const bool linked = mysql_affected_rows(db) > 0;
        mysql_close(db);

        if (!linked) {
            response.set_content("Binder or card not found.", "text/plain");
            response.status = 404;
            return;
        }

        response.status = 204;
    });

    // Remove a card from one binder.
    server.Delete(R"(/api/binders/([0-9]+)/cards/([0-9]+))", [password](const httplib::Request& request, httplib::Response& response) {
        // The route accepts only digits for the binder and card IDs.
        const string binderId = request.matches[1].str();
        const string cardId = request.matches[2].str();

        MYSQL* db = mysql_init(nullptr);
        if (db == nullptr) {
            response.status = 500;
            return;
        }

        if (!mysql_real_connect(db, "127.0.0.1", "root", password, "capstone", 3306, nullptr, 0)) {
            cerr << "Could not connect to remove binder card: " << mysql_error(db) << '\n';
            mysql_close(db);
            response.status = 500;
            return;
        }

        // Delete only the link for this binder and card.
        const string sql = "DELETE FROM binder_cards WHERE binder_id = " + binderId + " AND card_id = " + cardId;

        if (mysql_query(db, sql.c_str()) != 0) {
            cerr << "Could not remove binder card: " << mysql_error(db) << '\n';
            mysql_close(db);
            response.status = 500;
            return;
        }

        mysql_close(db);
        response.status = 204;
    });

    // Load the saved details for the card the user clicked.
    server.Get(R"(/api/cards/([0-9]+)/details)", [password](const httplib::Request& request, httplib::Response& response) {
        // The route only matches card IDs made up of digits.
        const string cardId = request.matches[1].str();

        MYSQL* db = mysql_init(nullptr);
        if (db == nullptr) {
            response.status = 500;
            return;
        }

        if (!mysql_real_connect(db, "127.0.0.1", "root", password, "capstone", 3306, nullptr, 0)) {
            cerr << "Could not connect to load card details: " << mysql_error(db) << '\n';
            mysql_close(db);
            response.status = 500;
            return;
        }

        // Set and rarity describe the printing. Condition describes the owned copies.
        const string sql =
            "SELECT JSON_OBJECT("
            "'cardId', c.card_id, 'pokemon', c.pokemon_name, "
            "'imageUrl', c.image_url, " // Send the saved image URL to the binder grid.
            "'setName', c.set_name, 'rarity', c.rarity, "
            "'conditions', COALESCE(("
            "SELECT JSON_ARRAYAGG(JSON_OBJECT("
            "'condition', o.card_condition, 'quantity', o.quantity)) "
            "FROM collection AS o WHERE o.card_id = c.card_id AND o.quantity > 0"
            "), JSON_ARRAY())) "
            "FROM cards AS c WHERE c.card_id = " + cardId;

        if (mysql_query(db, sql.c_str()) != 0) {
            cerr << "Could not load card details: " << mysql_error(db) << '\n';
            mysql_close(db);
            response.status = 500;
            return;
        }

        MYSQL_RES* result = mysql_store_result(db);
        if (result == nullptr) {
            mysql_close(db);
            response.status = 500;
            return;
        }

        // Send the details as JSON, or return 404 if the card ID is missing.
        MYSQL_ROW row = mysql_fetch_row(result);
        if (row != nullptr) {
            response.set_content(row[0], "application/json");
        } else {
            response.status = 404;
        }

        mysql_free_result(result);
        mysql_close(db);
    });

    // Save a new condition for a group of owned copies.
    server.Put(R"(/api/cards/([0-9]+)/condition)", [password](const httplib::Request& request, httplib::Response& response) {
        const string cardId = request.matches[1].str();

        // Read the old and new conditions from the request URL.
        if (!request.has_param("from") || !request.has_param("to")) {
            response.set_content("Choose both conditions.", "text/plain");
            response.status = 400;
            return;
        }

        const string oldCondition = request.get_param_value("from");
        const string newCondition = request.get_param_value("to");

        // Only these labels may be used in the SQL statements below.
        const auto isValidCondition = [](const string& condition) {
            return condition == "Unknown" || condition == "Near Mint" || condition == "Lightly Played" || condition == "Moderately Played" || condition == "Heavily Played" || condition == "Damaged";
        };

        if (!isValidCondition(oldCondition) || !isValidCondition(newCondition) || oldCondition == newCondition) {
            response.set_content("Choose a different valid condition.", "text/plain");
            response.status = 400;
            return;
        }

        MYSQL* db = mysql_init(nullptr);
        if (db == nullptr) {
            response.status = 500;
            return;
        }

        if (!mysql_real_connect(db, "127.0.0.1", "root", password, "capstone", 3306, nullptr, 0)) {
            cerr << "Could not connect to save condition: " << mysql_error(db) << '\n';
            mysql_close(db);
            response.status = 500;
            return;
        }

        // Roll back both changes if either statement fails.
        const auto failSave = [&](int status, const char* message) {
            mysql_rollback(db);
            mysql_close(db);
            response.set_content(message, "text/plain");
            response.status = status;
        };

        if (mysql_query(db, "START TRANSACTION") != 0) {
            failSave(500, "Could not start the condition update.");
            return;
        }

        // Copy the quantity to the new condition, adding to it if it already exists.
        const string moveSql =
            "INSERT INTO collection (card_id, card_condition, quantity) "
            "SELECT old_row.card_id, '" + newCondition + "', old_row.quantity "
            "FROM collection AS old_row "
            "WHERE old_row.card_id = " + cardId +
            " AND old_row.card_condition = '" + oldCondition + "' "
            "AND old_row.quantity > 0 "
            "ON DUPLICATE KEY UPDATE quantity = collection.quantity + old_row.quantity";

        if (mysql_query(db, moveSql.c_str()) != 0) {
            cerr << "Could not move condition quantity: " << mysql_error(db) << '\n';
            failSave(500, "Could not save the condition.");
            return;
        }

        if (mysql_affected_rows(db) == 0) {
            failSave(404, "No owned copies were found under the old condition.");
            return;
        }

        // Remove the old group after its quantity has been moved.
        const string deleteSql = "DELETE FROM collection WHERE card_id = " + cardId + " AND card_condition = '" + oldCondition + "'";

        if (mysql_query(db, deleteSql.c_str()) != 0 || mysql_commit(db) != 0) {
            cerr << "Could not finish the condition update: " << mysql_error(db) << '\n';
            failSave(500, "Could not save the condition.");
            return;
        }

        mysql_close(db);
        response.set_content("Condition saved.", "text/plain");
    });

    // Read the current card list from MySQL for My Cards and the binder picker.
    server.Get("/api/cards", [password](const httplib::Request&, httplib::Response& response) {
        MYSQL* db = mysql_init(nullptr);
        if (!db) {
            response.status = 500;
            response.set_content("Could not initialize MySQL.", "text/plain");
            return;
        }

        if (!mysql_real_connect(db, "127.0.0.1", "root", password,
                                "capstone", 3306, nullptr, 0)) {
            cerr << "Could not connect to load cards: " << mysql_error(db) << '\n';
            mysql_close(db);
            response.status = 500;
            response.set_content("Could not load cards.", "text/plain");
            return;
        }

        // Let MySQL encode each card as JSON and sum its copies across conditions.
        const char* sql =
            "SELECT JSON_OBJECT('cardId', c.card_id, 'pokemon', c.pokemon_name, "
            "'imageUrl', c.image_url, 'quantity', COALESCE(("
            "SELECT SUM(o.quantity) FROM collection AS o WHERE o.card_id = c.card_id"
            "), 0)) "
            "FROM cards AS c ORDER BY c.card_id";

        MYSQL_RES* result = mysql_query(db, sql) == 0 ? mysql_store_result(db) : nullptr;
        if (!result) {
            cerr << "Could not read cards: " << mysql_error(db) << '\n';
            mysql_close(db);
            response.status = 500;
            response.set_content("Could not load cards.", "text/plain");
            return;
        }

        // Join the JSON rows into one array for the browser.
        string cardDetails = "[";
        while (MYSQL_ROW row = mysql_fetch_row(result)) {
            if (cardDetails.size() > 1) {
                cardDetails += ",";
            }
            cardDetails += row[0];
        }
        cardDetails += "]";

        mysql_free_result(result);
        mysql_close(db);
        response.set_content(cardDetails, "application/json");
    });

    // Serve the JavaScript file when the browser requests it.
    server.Get("/script.js", [](const httplib::Request&, httplib::Response& response) {
        response.set_file_content("script.js", "text/javascript");
    });

    // Import a card from TCGdex and link it to the selected binder.
    server.Post("/api/binders/import-card", [password](const httplib::Request& request, httplib::Response& response) {
        // Read the values in the same order as the MySQL procedure parameters.
        string values[] = {
            request.get_param_value("binderId"),
            request.get_param_value("tcgdexId"),
            request.get_param_value("name"),
            request.get_param_value("setName"),
            request.get_param_value("cardNumber"),
            request.get_param_value("rarity"),
            request.get_param_value("imageUrl"),
            request.get_param_value("condition")
        };

        // Accept the same conditions offered in the pop-up.
        const string& condition = values[7];
        if (condition != "Keep existing" && condition != "Unknown" && condition != "Near Mint" &&
            condition != "Lightly Played" && condition != "Moderately Played" &&
            condition != "Heavily Played" && condition != "Damaged") {

            response.status = 400;
            response.set_content("Choose a valid card condition.", "text/plain");
            return;
        }

        const string& binderId = values[0];
        if (binderId.empty() || binderId.size() > 10 ||
            binderId.find_first_not_of("0123456789") != string::npos ||
            stoll(binderId) > 2147483647 || // Binder ID 0 saves ownership without creating a binder link.
            values[1].empty() || values[2].empty()) {

            response.status = 400;
            response.set_content("A valid binder, card ID, and card name are required.", "text/plain");
            return;
        }

        // Open a MySQL connection for this save request.
        MYSQL* db = mysql_init(nullptr);
        if (!db) {
            response.status = 500;
            response.set_content("Could not initialize MySQL.", "text/plain");
            return;
        }

        mysql_options(db, MYSQL_SET_CHARSET_NAME, "utf8mb4");
        if (!mysql_real_connect(db, "127.0.0.1", "root", password, "capstone", 3306, nullptr, 0)) {
            cerr << "Could not connect for card import: " << mysql_error(db) << '\n';
            mysql_close(db);
            response.status = 500;
            response.set_content("Could not connect to MySQL.", "text/plain");
            return;
        }

        // Use placeholders to pass the values to MySQL as data.
        const string sql = "CALL import_card_to_binder(?, ?, ?, ?, ?, ?, ?, ?)";
        MYSQL_STMT* statement = mysql_stmt_init(db);
        MYSQL_BIND parameters[8] = {};
        unsigned long lengths[8] = {};

        for (int index = 0; index < 8; ++index) {
            lengths[index] = static_cast<unsigned long>(values[index].size());
            parameters[index].buffer_type = MYSQL_TYPE_STRING;
            parameters[index].buffer = values[index].data();
            parameters[index].buffer_length = lengths[index];
            parameters[index].length = &lengths[index];
        }

        const bool saved = statement && mysql_stmt_prepare(statement, sql.c_str(), static_cast<unsigned long>(sql.size())) == 0 && mysql_stmt_bind_param(statement, parameters) == 0 && mysql_stmt_execute(statement) == 0;

        if (!saved) {
            cerr << "Card import failed: "
                 << (statement ? mysql_stmt_error(statement) : mysql_error(db)) << '\n';
        }

        if (statement) {
            mysql_stmt_close(statement);
        }
        mysql_close(db);

        if (!saved) {
            response.status = 500;
            response.set_content("Could not save the card to the binder.", "text/plain");
            return;
        }

        response.set_content("Card saved to binder.", "text/plain");
    });

    // Adds a card.
    server.Post("/api/cards", [&cards, password](const httplib::Request& request, httplib::Response& response) {
        string pokemonName = request.body; // Get the name of the Pokémon from the request body.
        Card newCard{}; // Create a new Card object.
        newCard.pokemon = pokemonName; // Set the Pokémon name.
        newCard.quantity = 1; // Default quantity to 1.

        // Ask the MySQL library to prepare a handle for this save.
        MYSQL* saveDb = mysql_init(nullptr);

        // A null pointer means MySQL couldn't prepare the handle.
        if (saveDb == nullptr) {
            response.status = 500; // HTTP 500 tells the browser the server couldn't process the request.
            response.set_content("Could not initialize MySQL.", "text/plain");

            return;
        }

        // Connect to the local capstone database.
        if (mysql_real_connect(saveDb, "127.0.0.1", "root", password,
                            "capstone", 3306, nullptr, 0) == nullptr) {
            cerr << "MySQL connection failed: " << mysql_error(saveDb) << '\n'; // Print the error in the terminal.
            mysql_close(saveDb); // Release the MySQL handle.
            response.status = 500; // Tell the browser the request failed.
            response.set_content("Could not connect to MySQL.", "text/plain");
            return; // Stop the Add Card handler.
        }

        string insertSql = "INSERT INTO cards (pokemon_name) VALUES (?)"; // Store the SQL for adding a card.

        MYSQL_STMT* insertStmt = mysql_stmt_init(saveDb); // Create a statement handle.
        if (insertStmt == nullptr) {
            mysql_close(saveDb); // Close the connection.
            response.status = 500;
            response.set_content("Could not create the insert statement.", "text/plain");
            return; // Stop before adding the card.
        }

        // Set up the Pokémon name for the ? in the SQL.
        unsigned long nameLength = static_cast<unsigned long>(pokemonName.size());
        MYSQL_BIND nameParam{};
        nameParam.buffer_type = MYSQL_TYPE_STRING;
        nameParam.buffer = pokemonName.data();
        nameParam.buffer_length = nameLength;
        nameParam.length = &nameLength;

        // Prepare the SQL, bind the name, and run the INSERT.
        if (mysql_stmt_prepare(insertStmt, insertSql.c_str(), static_cast<unsigned long>(insertSql.size())) != 0 || mysql_stmt_bind_param(insertStmt, &nameParam) != 0 || mysql_stmt_execute(insertStmt) != 0) {
            cerr << "Could not save card: " << mysql_stmt_error(insertStmt) << '\n';
            mysql_stmt_close(insertStmt); // Release the statement.
            mysql_close(saveDb); // Close the connection.
            response.status = 500;
            response.set_content("Could not save the card.", "text/plain");
            return; // Stop before adding the card to the list.
        }

        newCard.cardId = static_cast<int>(mysql_stmt_insert_id(insertStmt)); // Store the new card's ID.
        mysql_stmt_close(insertStmt); // Release the statement handle.
        mysql_close(saveDb); // Close the connection after saving.

        cards.push_back(newCard); // Add the new card to the inventory.
        response.set_content("Card added", "text/plain"); // Respond with a confirmation message.
    });
    
    // Updates a cards quantity.
    server.Put("/api/cards", [&cards, password](const httplib::Request& request, httplib::Response& response) {
        string ownershipData = request.body; // Get the ownership data from the request body.
        size_t separator = ownershipData.find('\n'); // Find the separator between the Pokémon name and the ownership status.

        if (separator == string::npos) { // If the separator is not found, return a bad request response.
            response.status = 400; // Bad Request
            return;
        }

        string cardIdText = ownershipData.substr(0, separator); // Read the card ID before the newline.
        
        string quantityText = ownershipData.substr(separator + 1); // Extract the quantity after the newline.
        
        if (quantityText.empty()) { // If the quantity is empty, return a bad request response.
            response.status = 400; // Bad Request
            return;
        }

        for (char character : quantityText) { // Check if the quantity contains only digits.
            if (!isdigit(static_cast<unsigned char>(character))) { // If a non-digit character is found, return a bad request response.
                response.status = 400; // Bad Request
                return;
            }
        }

        if (quantityText.length() > 3) { // If the quantity is too long (more than 3 digits), return a bad request response.
            response.status = 400; // Bad Request
            return;
        }

        int quantity = stoi(quantityText); // Convert the quantity to an integer.

        // Validate the card ID before using it in the MySQL query.
        if (cardIdText.empty() || cardIdText.size() > 10 ||
            cardIdText.find_first_not_of("0123456789") != string::npos) {
            response.status = 400;
            response.set_content("Invalid card ID.", "text/plain");
            return;
        }

            // Open a connection to save the quantity.
            MYSQL* saveDb = mysql_init(nullptr);

            if (saveDb == nullptr) {
                response.status = 500;
                return;
            }

            // Count an unchanged quantity as a successful save.
            if (mysql_real_connect(saveDb, "127.0.0.1", "root", password, "capstone", 3306, nullptr, CLIENT_FOUND_ROWS) == nullptr) {
                cerr << "MySQL connection failed: " << mysql_error(saveDb) << '\n';
                mysql_close(saveDb);
                response.status = 500;
                return;
            }

            const string savedCardId = cardIdText;
            const string newQuantity = to_string(quantity);

             // Use the owned condition, or reuse the sole saved condition at zero copies.
            // A card with no saved condition starts under Unknown.
            const string updateSql =
                "INSERT INTO collection (card_id, card_condition, quantity) "
                "SELECT " + savedCardId + ", "
                "COALESCE(MAX(CASE WHEN owned.quantity > 0 THEN owned.card_condition END), "
                "CASE WHEN COUNT(*) = 1 THEN MAX(owned.card_condition) END, 'Unknown'), "
                + newQuantity + " "
                "FROM collection AS owned "
                "WHERE owned.card_id = " + savedCardId + " "
                "HAVING COUNT(CASE WHEN owned.quantity > 0 THEN 1 END) <= 1 "
                "ON DUPLICATE KEY UPDATE quantity = " + newQuantity;

            if (mysql_query(saveDb, updateSql.c_str()) != 0) {
                cerr << "Could not save quantity: " << mysql_error(saveDb) << '\n';
                mysql_close(saveDb);
                response.status = 500;
                return;
            }

            // Skip the save when multiple owned conditions exist.
            if (mysql_affected_rows(saveDb) == 0) {
                mysql_close(saveDb);
                response.set_content("This card has copies in multiple conditions.", "text/plain");
                response.status = 409;
                return;
            }

            mysql_close(saveDb);

            // Update the Home list if this card is already loaded there.
            for (Card& card : cards) {
                if (to_string(card.cardId) == savedCardId) {
                    card.quantity = quantity;
                    break;
                }
            }

            response.set_content("Quantity updated", "text/plain");

    });

    // Removes a card.
    server.Delete("/api/cards", [&cards](const httplib::Request& request, httplib::Response& response) {
        string pokemonName = request.body; // Get the name of the Pokémon to remove from the request body.

        for (int i = 0; i < cards.size(); i++) {
            if (cards[i].pokemon == pokemonName) {
                cards.erase(cards.begin() + i); // Remove the card from the inventory.
                response.set_content("Card removed", "text/plain"); // Respond with a confirmation message.
                return;
            }
        }
        
        response.status = 404; // Not Found if the Pokémon name is not in the inventory.

    });

    server.listen("127.0.0.1", 8080); // Start the server on localhost:8080


    return 0;
    
}