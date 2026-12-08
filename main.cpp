#include <iostream>  // Provides cout and cerr for startup messages and error logs.
#include <string>  // Provides string and wstring for text, SQL, and WinHTTP paths.
#include <vector>  // Provides vector for the in-memory list of cards.
#include <cctype>  // Provides isdigit for validating the quantity text.
#include <cstdlib>  // Provides getenv for reading the database password from the environment.

#include "httplib.h"  // Provides the HTTP server, route handlers, and URL encoding.
#include <mysql.h>  // Provides the MySQL connection, query, and prepared-statement APIs.
#include <memory>  // Provides unique_ptr for automatic WinHTTP handle cleanup.
#include <winhttp.h>  // Provides the Windows HTTPS client used to contact TCGdex.

using namespace std;  

struct Card {  // Groups the fields held for each in-memory card.
    string pokemon;  // Stores the Pokémon name.
    int quantity;  // Stores the number of owned copies represented by this entry.
    string setName;  // Holds a set name when supplied.
    string cardNumber;  // Holds the collector number within a set when supplied.
    string version;  // Holds a card version when supplied.
    int cardId = 0; // Store the card's MySQL ID.  // Uses zero until a local database ID is available.
    string imageUrlJson = "null"; // Store the image URL as a JSON value.  // Defaults the JSON image value to null.
};  

int main() {
    vector<Card> cards;  // Creates the in-memory list populated during startup.

    // Use the same password and connection settings as mysql_test.cpp.
    const char* password = std::getenv("CAPSTONE_DB_PASSWORD");  // Reads the password from the process environment.
    if (password == nullptr) {  // Stops startup when the environment variable is missing.
        cerr << "CAPSTONE_DB_PASSWORD is not set.\n";  // Writes a diagnostic to the server standard error stream.
        return 1; 
    }  

    MYSQL* db = mysql_init(nullptr);  // Allocates a MySQL client handle before opening the connection.
    if (db == nullptr) {  // Handles failure to allocate the MySQL client handle.
        cerr << "Could not initialize MySQL.\n";  // Writes a diagnostic to the server standard error stream.
        return 1; 
    }  

    if (!mysql_real_connect(db, "127.0.0.1", "root", password,  // Attempts a connection to MySQL on the server machine as root.
                            "capstone", 3306, nullptr, 0)) {  // Selects the capstone database on port 3306 with default socket and client flags.
        cerr << "MySQL connection failed: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
        mysql_close(db);  // Closes the MySQL connection and frees its client handle.
        return 1; 
    }  

    // Load each card's name, quantity, and ID.
    const char* loadCardsSql =  // Assembles the startup query from adjacent C++ string literals.
        "SELECT c.pokemon_name, COALESCE(SUM(o.quantity), 0), c.card_id, "  // Selects the card name, total quantity across collection rows, and local ID.
        "COALESCE(JSON_QUOTE(c.image_url), 'null') "  // Escapes the URL as a JSON string or supplies the JSON literal null.
        "FROM cards AS c "  // Starts with every saved card.
        "LEFT JOIN collection AS o ON o.card_id = c.card_id "  // Includes cards with zero collection rows by using a LEFT JOIN.
        "GROUP BY c.card_id, c.pokemon_name "  // Combines multiple collection rows into one group per card.
        "ORDER BY c.card_id";     // Loads the results in local card ID order.

    if (mysql_query(db, loadCardsSql) != 0) {  // Runs the startup query and handles a nonzero MySQL error code.
        cerr << "Could not load cards: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
        mysql_close(db);  // Closes the MySQL connection and frees its client handle.
        return 1;  
    }  

    MYSQL_RES* result = mysql_store_result(db);  // Buffers the result returned by the previous SELECT so its rows can be read.
    if (result == nullptr) {  // Checks for failure to retrieve the query result.
        cerr << "Could not read card results: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
        mysql_close(db);  // Closes the MySQL connection and frees its client handle.
        return 1;  
    }  

    while (MYSQL_ROW row = mysql_fetch_row(result)) {  // Fetches one row per iteration and stops when MySQL returns no more rows.
        if (row[0] != nullptr) {  // Skips rows that have no Pokémon name.

        // Read the quantity from the second SQL column.
        int quantity = stoi(row[1]);  // Converts the quantity returned as text in the second column to an integer.
        cards.push_back({row[0], quantity, "", "", "", stoi(row[2]), row[3]});  // Builds one Card from the row and leaves the three fields absent from this query empty.
        }  
    }  

    mysql_free_result(result);  // Releases the buffered query result once its row data is no longer needed.
    mysql_close(db);  // Closes the MySQL connection and frees its client handle.

    cout << "Loaded " << cards.size() << " card(s) from MySQL.\n";  // Logs the number of initial entries loaded into memory.
    
    httplib::Server server;  // Creates the server that will hold the HTTP route registrations.

    // Fetch JSON from the fixed TCGdex host for our catalog routes.
    const auto fetchCatalog = [](const wstring& path, httplib::Response& response) {  // Defines a reusable TCGdex request function that writes directly to the browser response.

        // Close each Windows HTTP handle automatically when the route finishes.
        using HttpHandle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;  // Pairs each opaque HTTP handle with WinHttpCloseHandle as its deleter.
        HttpHandle session(  // Creates a managed WinHTTP session handle.
            WinHttpOpen(L"Pokemon Binder", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,  // Identifies the app to WinHTTP and selects the default proxy configuration.
                        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0),  // Supplies no explicit proxy or bypass list and opens a synchronous session.
            WinHttpCloseHandle  // Registers the cleanup function for this handle.
        ); 

        if (!session) {  // Handles failure to initialize the WinHTTP session.
            response.status = 502;  // Sets HTTP 502 because the server could not obtain a usable upstream catalog response.
            response.set_content("Could not start the catalog connection.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        WinHttpSetTimeouts(session.get(), 3000, 3000, 5000, 5000);  // Sets resolve and connect timeouts to 3 seconds and send and receive timeouts to 5 seconds.

        HttpHandle connection(  // Creates a managed handle for communicating with the catalog host.
            WinHttpConnect(session.get(), L"api.tcgdex.net", INTERNET_DEFAULT_HTTPS_PORT, 0), WinHttpCloseHandle  // Targets api.tcgdex.net on the default HTTPS port.
        );
        HttpHandle catalogRequest(  // Creates a managed request handle for one catalog GET.
            connection ? WinHttpOpenRequest(connection.get(), L"GET", path.c_str(), nullptr,   // Opens the request only if a connection handle exists and uses the supplied wide-string path.
                                            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE |   // Uses default accept types, supplies no referrer, and enables HTTPS.
                                            WINHTTP_FLAG_ESCAPE_DISABLE) : nullptr,  // Keeps the path escaping supplied by the caller and yields null if the connection failed.
                                            WinHttpCloseHandle  // Assigns the cleanup function for the request handle.
        );

        if (!catalogRequest ||  // Treats a missing request handle as an upstream failure.
            !WinHttpSendRequest(catalogRequest.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0,   // Sends the GET with no additional request headers.
            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(catalogRequest.get(), nullptr)) {  // Supplies no request body and waits for the response headers if the send succeeds.

            response.status = 502;  // Sets HTTP 502 because the server could not obtain a usable upstream catalog response.
            response.set_content("Could not reach TCGdex.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        // Check the catalog's status before sending its response to the browser.
        DWORD status = 0;  // Reserves storage for the HTTP status reported by TCGdex.
        DWORD statusSize = sizeof(status);  // Gives WinHTTP the size of the status buffer in bytes.

        if (!WinHttpQueryHeaders(catalogRequest.get(),  // Reads the status from the upstream response headers.
                                 WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,  // Requests the HTTP status as a number instead of header text.
                                 WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize,  // Supplies the output buffer and its size without looking up a named header.
                                 WINHTTP_NO_HEADER_INDEX) || status != 200) {  // Rejects a failed status lookup or any upstream status other than 200.
            response.status = 502;  // Sets HTTP 502 because the server could not obtain a usable upstream catalog response.
            response.set_content("TCGdex did not return search results.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        // Read the response in chunks and return it as JSON.
        string body;  // Accumulates the upstream JSON response as bytes.
        char buffer[4096];  // Allocates a reusable buffer for reading up to 4 KiB at a time.
        while (true) {  // Keeps reading until the response ends or an error occurs.
            DWORD bytesRead = 0;  // Resets the byte count for this read.
            if (!WinHttpReadData(catalogRequest.get(), buffer, sizeof(buffer), &bytesRead) ||  // Attempts to fill the buffer and records the number of bytes received.
                body.size() + bytesRead > 2 * 1024 * 1024) {  // Rejects a response that would grow past 2 MiB.
                response.status = 502;  // Sets HTTP 502 because the server could not obtain a usable upstream catalog response.
                response.set_content("Could not read the catalog response.", "text/plain");  // Sends the stated message to the browser as plain text.
                return;  
            }  
            if (bytesRead == 0) {  // Detects the end of the response body.
                break;  // Leaves the read loop so the completed body can be sent.
            }  
            body.append(buffer, bytesRead);  // Appends only the bytes actually read.
        }  

        response.set_content(body, "application/json");  // Sends the accumulated catalog response to the browser as JSON.
    };  

    // Search for cards by name.
    server.Get("/api/catalog/search", [fetchCatalog](const httplib::Request& request, httplib::Response& response) {  // Registers the browser's card-name search endpoint and captures the catalog helper by value.
        const string name = request.get_param_value("name");  // Reads the search term from the name query parameter.
        if (name.empty() || name.size() > 100) {  // Requires a nonempty search term of at most 100 bytes.
            response.status = 400;  // Sets HTTP 400 because the request input failed validation.
            response.set_content("Enter a card name up to 100 bytes.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        const string encodedName = httplib::encode_uri_component(name);  // Percent-encodes the term so its characters stay within the query parameter.
        fetchCatalog(L"/v2/en/cards?name=" + wstring(encodedName.begin(), encodedName.end()), response);  // Requests English card matches using the encoded term in a WinHTTP wide-string path.
    });  

    // Load details for one TCGdex printing through our server.
    server.Get("/api/catalog/card", [fetchCatalog](const httplib::Request& request, httplib::Response& response) {  // Registers the endpoint that retrieves one TCGdex printing.
        const string cardId = request.get_param_value("id");  // Reads the public catalog ID from the id query parameter.
        const string allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_";  // Defines the characters permitted in catalog card IDs.

        // Only allow card ID characters in the catalog path.
        if (cardId.empty() || cardId.size() > 100 ||  // Starts checking that the ID is present and within the byte limit.
            cardId == "." || cardId == ".." ||  // Rejects the two special path segments for current and parent directories.
            cardId.find_first_not_of(allowed) != string::npos) {  // Rejects any character outside the ID allowlist.
            response.status = 400;  // Sets HTTP 400 because the request input failed validation.
            response.set_content("Invalid card ID.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        fetchCatalog(L"/v2/en/cards/" + wstring(cardId.begin(), cardId.end()), response);  // Fetches the single English card record from TCGdex.
    });  

    // Load English sets in release order, with the newest first.
    server.Get("/api/catalog/sets", [fetchCatalog](const httplib::Request&, httplib::Response& response) {  // Registers the endpoint for listing sets without requiring request parameters.
        fetchCatalog(L"/v2/en/sets?sort:field=releaseDate&sort:order=DESC", response);  // Asks TCGdex to sort English sets by release date, newest first.
    });  

    // Load the card list for one set using its TCGdex ID.
    server.Get("/api/catalog/set", [fetchCatalog](const httplib::Request& request, httplib::Response& response) {  // Registers the endpoint for retrieving one set.
        const string setId = request.get_param_value("id");  // Reads the requested set ID from the URL.

        // Accept only the characters used in set IDs before building the URL.
        if (setId.empty() || setId.size() > 100 ||  // Requires a nonempty set ID at most 100 bytes long.
            setId == "." || setId == ".." ||  // Rejects current-directory and parent-directory path segments.
            setId.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_") != string::npos) {  // Rejects any character outside the set ID allowlist.
            response.status = 400;  // Sets HTTP 400 because the request input failed validation.
            response.set_content("Invalid set ID.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        fetchCatalog(L"/v2/en/sets/" + wstring(setId.begin(), setId.end()), response);  // Fetches the English set record, which includes its cards.
    });  

    // Serve the index.html file when the root URL is accessed
    server.Get("/", [](const httplib::Request&, httplib::Response& response) {  // Registers the homepage route.
        response.set_file_content("index.html", "text/html");  // Sends the local HTML document as the browser's page.
    });  

    server.Get("/style.css", [](const httplib::Request&, httplib::Response& response) {  // Registers the route the browser uses to load the stylesheet.
        response.set_file_content("style.css", "text/css");  // Serves the local stylesheet with a CSS content type.
    });  

    server.set_mount_point("/images", "./images"); // Serve image files from the local images folder.  // Maps the /images URL prefix to the images directory under the server's working directory.

    // Mark a printing as unowned while keeping its binder links.
    server.Put("/api/collection/mark-unowned", [password](const httplib::Request& request, httplib::Response& response) {  // Registers the action that clears ownership for a printing while preserving binder membership.
        const string cardId = request.get_param_value("tcgdexId");  // Reads the external printing ID used to find the card in MySQL.

        // Accept only letters, numbers, dots, hyphens, and underscores.
        const string allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_";  // Defines the allowed characters for a submitted printing ID.
        if (cardId.empty() || cardId.size() > 100 ||  // Requires a printing ID within the allowed length.
            cardId.find_first_not_of(allowed) != string::npos) {  // Rejects an empty printing ID or one longer than 100 bytes.
            response.status = 400;  // Rejects characters outside the ID allowlist before the ID is used in SQL.
            response.set_content("Invalid card ID.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        MYSQL* db = mysql_init(nullptr);  // Allocates a MySQL client handle before opening the connection.
        if (!db) {  // Handles failure to allocate the MySQL client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not initialize MySQL.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        if (!mysql_real_connect(db, "127.0.0.1", "root", password,  // Connects to the local capstone MySQL database and enters this branch if the connection fails.
                                "capstone", 3306, nullptr, 0)) {  // Uses the capstone schema on the standard MySQL port with default socket and client options.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not connect to MySQL.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        // Clear the owned quantity for every condition of this printing.
        const string sql =  // Assembles an UPDATE that targets the collection rows for one printing.
            "UPDATE collection AS owned "  // Updates the collection table under the alias owned.
            "JOIN cards AS c ON c.card_id = owned.card_id "  // Joins each collection row to its card record through the local ID.
            "SET owned.quantity = 0 "  // Sets the quantity to zero for every matched condition row.
            "WHERE c.tcgdex_id = '" + cardId + "'";  // Limits the update to the requested external printing ID.

        if (mysql_query(db, sql.c_str()) != 0) {  // Sends the assembled SQL to MySQL and checks for an execution error.
            cerr << "Could not clear card ownership: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not mark the card as unowned.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        mysql_close(db);  // Closes the MySQL connection and frees its client handle.
        response.set_content("Card marked as unowned.", "text/plain");  // Sends the stated message to the browser as plain text.
    });  

    // Return the TCGdex IDs of printings with at least one owned copy.
    server.Get("/api/collection/owned-ids", [password](const httplib::Request&, httplib::Response& response) {  // Registers the endpoint that supplies the browser with the owned-printing IDs.
        MYSQL* db = mysql_init(nullptr);  // Allocates a MySQL client handle before opening the connection.
        if (!db) {  // Handles failure to allocate the MySQL client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not initialize MySQL.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        if (!mysql_real_connect(db, "127.0.0.1", "root", password,  // Connects to the local capstone MySQL database and enters this branch if the connection fails.
                                "capstone", 3306, nullptr, 0)) {  // Uses the capstone schema on the standard MySQL port with default socket and client options.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not connect to MySQL.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        // EXISTS counts a printing once even if it has several condition rows.
        const char* sql =  // Assembles the SQL from the following C++ string fragments.
            "SELECT COALESCE(JSON_ARRAYAGG(c.tcgdex_id), JSON_ARRAY()) "  // Aggregates external IDs into one JSON array and uses an empty array when no cards qualify.
            "FROM cards AS c "  // Reads the candidate printing IDs from the cards table.
            "WHERE c.tcgdex_id IS NOT NULL AND EXISTS ("  // Requires a TCGdex ID and at least one qualifying collection row.
            "    SELECT 1 FROM collection AS o "  // Checks only for existence, so the selected value inside the subquery is immaterial.
            "    WHERE o.card_id = c.card_id AND o.quantity > 0"  // Requires the matching collection row to have a positive quantity.
            ")";  // Closes the EXISTS condition.

        MYSQL_RES* result = nullptr;  // Starts with no result so both query and result retrieval failures can be handled.
        if (mysql_query(db, sql) == 0) {  // Retrieves a result only after MySQL accepts the query.
            result = mysql_store_result(db);  // Buffers the returned JSON row.
        }  

        if (result) {  // Checks that MySQL returned a result set.
            MYSQL_ROW row = mysql_fetch_row(result);  // Reads the first result row, or receives a null pointer if there are no rows.
            response.set_content(row && row[0] ? row[0] : "[]", "application/json");  // Returns the JSON in the first available cell, using an empty JSON array if the cell is missing.
            mysql_free_result(result);  // Releases the buffered query result once its row data is no longer needed.
        } else {  // Handles the alternative when the preceding condition was false.
            cerr << "Could not load owned card IDs: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not load owned cards.", "text/plain");  // Sends the stated message to the browser as plain text.
        }  

        mysql_close(db);  // Closes the MySQL connection and frees its client handle.
    });  

    // Run this code when the browser requests GET /api/binders.
    // Capture password so the handler can use the app's MySQL credentials.
    server.Get("/api/binders", [password](const httplib::Request&, httplib::Response& response) {  // Registers the binder list endpoint with access to the database password.

        // Create a MySQL handle for this request.
        MYSQL* db = mysql_init(nullptr);  // Allocates a MySQL client handle before opening the connection.

        if (db == nullptr) {  // Handles failure to allocate the MySQL client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        // Connect to the same capstone database you queried in Workbench.
        if (mysql_real_connect(db, "127.0.0.1", "root", password, "capstone", 3306, nullptr, 0) == nullptr) {  // Connects to the local capstone MySQL database and enters this branch if the connection fails.
            cerr << "Could not connect to load binders: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        // Use the query you tested. It returns one row containing a JSON list.
        const string sql =  // Assembles the SQL from the following C++ string fragments.
            "SELECT COALESCE("  // Starts a fallback expression for the JSON result.
            "JSON_ARRAYAGG(JSON_OBJECT('binderId', binder_id, 'name', binder_name)), "  // Creates an array of objects with the binder ID and display name.
            "JSON_ARRAY()) "  // Returns an empty array when the aggregate has no binders.
            "FROM capstone.binders";  // Reads the binder records from the capstone database.

        // Run the query. Log any MySQL error in the server terminal.
        if (mysql_query(db, sql.c_str()) != 0) {  // Sends the assembled SQL to MySQL and checks for an execution error.
            cerr << "Could not load binders: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        // Read the query result so we can send it to the browser.
        MYSQL_RES* result = mysql_store_result(db);  // Buffers the result returned by the previous SELECT so its rows can be read.
        if (result == nullptr) {  // Checks for failure to retrieve the query result.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        // row[0] is the first cell, the same JSON list you saw in Workbench.
        MYSQL_ROW row = mysql_fetch_row(result);  // Reads the first result row, or receives a null pointer if there are no rows.
        if (row != nullptr && row[0] != nullptr) {  // Checks that both the row and its first column are present.
            response.set_content(row[0], "application/json");  // Sends the JSON text produced by MySQL from the first column.
        } else {  // Handles the alternative when the preceding condition was false.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
        }  

        // Release the query result and close this request's connection.
        mysql_free_result(result);  // Releases the buffered query result once its row data is no longer needed.
        mysql_close(db);  // Closes the MySQL connection and frees its client handle.
    });  

    // Create a new binder with the name entered by the user.
    server.Post("/api/binders", [password](const httplib::Request& request, httplib::Response& response) {  // Registers the action for creating a binder.
        string name = request.get_param_value("name");  // Reads the requested binder name from the form parameters.
        const auto first = name.find_first_not_of(" \t\r\n");  // Locates the first character other than a space, tab, carriage return, or line feed.

        if (first == string::npos) {  // Rejects an empty or whitespace-only name.
            response.status = 400;  // Sets HTTP 400 because the request input failed validation.
            response.set_content("Enter a binder name.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        // Trim whitespace before checking the length and saving the name.
        name = name.substr(first, name.find_last_not_of(" \t\r\n") - first + 1);  // Keeps only the text from the first through the last non-whitespace character.
        if (name.size() > 100) {  // Applies the 100-byte limit to the trimmed name.
            response.status = 400;  // Sets HTTP 400 because the request input failed validation.
            response.set_content("Binder names can be up to 100 bytes.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        MYSQL* db = mysql_init(nullptr);  // Allocates a MySQL client handle before opening the connection.
        if (!db) {  // Handles failure to allocate the MySQL client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not initialize MySQL.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        mysql_options(db, MYSQL_SET_CHARSET_NAME, "utf8mb4");  // Requests utf8mb4 so the connection can send Unicode text, including emoji.
        if (!mysql_real_connect(db, "127.0.0.1", "root", password,  // Connects to the local capstone MySQL database and enters this branch if the connection fails.
                                "capstone", 3306, nullptr, 0)) {  // Uses the capstone schema on the standard MySQL port with default socket and client options.
            cerr << "Could not connect to create binder: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not connect to MySQL.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        // Pass the binder name as data so punctuation works in names.
        const string sql = "INSERT INTO binders (binder_name) VALUES (?)";  // Uses a placeholder for the new binder's name.
        MYSQL_STMT* statement = mysql_stmt_init(db);  // Allocates a prepared-statement handle on this connection.
        unsigned long nameLength = static_cast<unsigned long>(name.size());  // Converts the name's byte count to the type expected by the MySQL API.
        MYSQL_BIND parameter = {};  // Zero-initializes the structure describing the bound value.
        parameter.buffer_type = MYSQL_TYPE_STRING;  // Tells MySQL that the value bound to the placeholder is text.
        parameter.buffer = name.data();  // Points the binding at the name's character storage.
        parameter.buffer_length = nameLength;  // Supplies the buffer length in bytes.
        parameter.length = &nameLength;  // Points to the actual length of the input value.

        const bool created = statement &&  // Starts a short-circuit chain so each database step runs only after the previous step succeeds.
            mysql_stmt_prepare(statement, sql.c_str(), static_cast<unsigned long>(sql.size())) == 0 &&  // Prepares the SQL template and supplies its length in bytes.
            mysql_stmt_bind_param(statement, &parameter) == 0 &&  // Binds the name to the single placeholder.
            mysql_stmt_execute(statement) == 0;  // Executes the insert and records whether every step succeeded.

        if (!created) {  // Logs an error if any step in the prepared insert failed.
            cerr << "Could not create binder: "  // Writes a diagnostic to the server standard error stream.
                 << (statement ? mysql_stmt_error(statement) : mysql_error(db)) << '\n';  // Uses the statement error when a statement exists and the connection error otherwise.
        }  

        if (statement) {  // Checks that there is a statement handle to release.
            mysql_stmt_close(statement);  // Releases the prepared statement before the connection closes.
        }  
        mysql_close(db);  // Closes the MySQL connection and frees its client handle.

        if (!created) {  // Returns a server error to the browser if the binder insert failed.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not create the binder.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        response.status = 201;  // Sets HTTP 201 to indicate that a new binder was created.
        response.set_content("Binder created.", "text/plain");  // Sends the stated message to the browser as plain text.
    });  

    // Load the cards linked to the selected binder.
    server.Get(R"(/api/binders/([0-9]+)/cards)", [password](const httplib::Request& request, httplib::Response& response) {  // Registers a card-list endpoint whose binder ID path segment must be numeric.
        
        // The route accepts only digits for the binder ID.
        const string binderId = request.matches[1].str();  // Extracts the binder ID from the first regex capture group.

        MYSQL* db = mysql_init(nullptr);  // Allocates a MySQL client handle before opening the connection.
        if (db == nullptr) {  // Handles failure to allocate the MySQL client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        if (mysql_real_connect(db, "127.0.0.1", "root", password, "capstone", 3306, nullptr, 0) == nullptr) {  // Connects to the local capstone MySQL database and enters this branch if the connection fails.
            cerr << "Could not connect to load binder cards: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        // Return each linked card's ID, name, and total owned quantity.
        const string sql =  // Assembles the SQL from the following C++ string fragments.
            "SELECT COALESCE("  // Starts a SELECT expression that provides a fallback when the aggregate returns NULL.
            "JSON_ARRAYAGG(JSON_OBJECT("  // Builds a JSON array of card objects for the selected binder.
            "'cardId', c.card_id, 'pokemon', c.pokemon_name, "  // Names the local card ID and Pokémon name fields expected by the browser.
            "'imageUrl', c.image_url, " // Include the saved image URL in the binder grid.  // Adds the saved URL used for the card image.
            "'quantity', COALESCE(("  // Begins a per-card quantity calculation with a fallback.
            "SELECT SUM(o.quantity) FROM capstone.collection AS o "  // Totals the saved quantities across all conditions for this card.
            "WHERE o.card_id = c.card_id"  // Restricts the total to the current card.
            "), 0))), "  // Uses zero when the card has no matching collection rows.
            "JSON_ARRAY()) "  // Uses an empty JSON array when there are no matching rows.
            "FROM capstone.binder_cards AS bc "  // Starts from the links between binders and cards.
            "JOIN capstone.cards AS c ON c.card_id = bc.card_id "  // Joins to the card table to retrieve each linked card's metadata.
            "WHERE bc.binder_id = " + binderId;  // Filters the links to the numeric binder ID taken from the route.

        if (mysql_query(db, sql.c_str()) != 0) {  // Sends the assembled SQL to MySQL and checks for an execution error.
            cerr << "Could not load binder cards: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        MYSQL_RES* result = mysql_store_result(db);  // Buffers the result returned by the previous SELECT so its rows can be read.
        if (result == nullptr) {  // Checks for failure to retrieve the query result.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        MYSQL_ROW row = mysql_fetch_row(result);  // Reads the first result row, or receives a null pointer if there are no rows.
        if (row != nullptr && row[0] != nullptr) {  // Checks that MySQL supplied a row containing the binder's JSON array.
            response.set_content(row[0], "application/json");  // Sends the JSON text produced by MySQL from the first column.
        } else {  // Handles the alternative when the preceding condition was false.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
        }  

        mysql_free_result(result);  // Releases the buffered query result once its row data is no longer needed.
        mysql_close(db);  // Closes the MySQL connection and frees its client handle.
    });  


    // Add an existing catalog card to one binder.
    server.Put(R"(/api/binders/([0-9]+)/cards/([0-9]+))", [password](const httplib::Request& request, httplib::Response& response) {  // Registers the PUT action for linking a saved card to a binder.
        // The route accepts only digits for the binder and card IDs.
        const string binderId = request.matches[1].str();  // Reads the numeric binder ID from the first regex capture group.
        const string cardId = request.matches[2].str();  // Extracts the card ID from the second regex capture group.

        MYSQL* db = mysql_init(nullptr);  // Allocates a MySQL client handle before opening the connection.
        if (db == nullptr) {  // Handles failure to allocate the MySQL client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        // Count an existing link as a successful request.
        if (!mysql_real_connect(db, "127.0.0.1", "root", password, "capstone", 3306, nullptr, CLIENT_FOUND_ROWS)) {  // Opens the connection with CLIENT_FOUND_ROWS so an already-existing link can count as success.
            cerr << "Could not connect to add binder card: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        // Create the link only if both records exist. Keep one link per card and binder.
        const string sql =  // Assembles the SQL from the following C++ string fragments.
            "INSERT INTO binder_cards (binder_id, card_id) "  // Inserts a pair into the binder-to-card link table.
            "SELECT b.binder_id, c.card_id FROM binders AS b CROSS JOIN cards AS c "  // Looks up a candidate binder and card to provide the two foreign keys.
            "WHERE b.binder_id = " + binderId + " AND c.card_id = " + cardId +  // Limits the candidate pair to the numeric IDs from the route.
            " ON DUPLICATE KEY UPDATE card_id = binder_cards.card_id";  // Leaves an existing binder-card link unchanged when the key already exists.

        if (mysql_query(db, sql.c_str()) != 0) {  // Sends the assembled SQL to MySQL and checks for an execution error.
            cerr << "Could not add binder card: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        const bool linked = mysql_affected_rows(db) > 0;  // Records whether a new or existing link was found before closing the connection.
        mysql_close(db);  // Closes the MySQL connection and frees its client handle.

        if (!linked) {  // Handles the case where no binder and card pair matched.
            response.set_content("Binder or card not found.", "text/plain");  // Sends the stated message to the browser as plain text.
            response.status = 404;  // Sets HTTP 404 because the requested record or matching entry was not found.
            return;  
        }  

        response.status = 204;  // Sets HTTP 204 to indicate success with no response body.
    });  

    // Remove a card from one binder.
    server.Delete(R"(/api/binders/([0-9]+)/cards/([0-9]+))", [password](const httplib::Request& request, httplib::Response& response) {  // Registers the DELETE action for removing one binder-card link.
        // The route accepts only digits for the binder and card IDs.
        const string binderId = request.matches[1].str();  // Reads the numeric binder ID from the first regex capture group.
        const string cardId = request.matches[2].str();  // Reads the numeric card ID from the second regex capture group.

        MYSQL* db = mysql_init(nullptr);  // Allocates a MySQL client handle before opening the connection.
        if (db == nullptr) {  // Handles failure to allocate the MySQL client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        if (!mysql_real_connect(db, "127.0.0.1", "root", password, "capstone", 3306, nullptr, 0)) {  // Connects to the local capstone MySQL database and enters this branch if the connection fails.
            cerr << "Could not connect to remove binder card: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        // Delete only the link for this binder and card.
        const string sql = "DELETE FROM binder_cards WHERE binder_id = " + binderId + " AND card_id = " + cardId;  // Deletes only the row matching both numeric path IDs.

        if (mysql_query(db, sql.c_str()) != 0) {  // Sends the assembled SQL to MySQL and checks for an execution error.
            cerr << "Could not remove binder card: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        mysql_close(db);  // Closes the MySQL connection and frees its client handle.
        response.status = 204;  // Sets HTTP 204 to indicate success with no response body.
    });  

    // Load the saved details for the card the user clicked.
    server.Get(R"(/api/cards/([0-9]+)/details)", [password](const httplib::Request& request, httplib::Response& response) {  // Registers the details endpoint for a local database card ID.
        // The route only matches card IDs made up of digits.
        const string cardId = request.matches[1].str();  // Extracts the local card ID from the first regex capture group.

        MYSQL* db = mysql_init(nullptr);  // Allocates a MySQL client handle before opening the connection.
        if (db == nullptr) {  // Handles failure to allocate the MySQL client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        if (!mysql_real_connect(db, "127.0.0.1", "root", password, "capstone", 3306, nullptr, 0)) {  // Connects to the local capstone MySQL database and enters this branch if the connection fails.
            cerr << "Could not connect to load card details: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        // Set and rarity describe the printing. Condition describes the owned copies.
        const string sql =  // Assembles the SQL from the following C++ string fragments.
            "SELECT JSON_OBJECT("  // Begins assembling the JSON object for one saved card.
            "'cardId', c.card_id, 'pokemon', c.pokemon_name, "  // Includes the local card ID and display name.
            "'imageUrl', c.image_url, " // Send the saved image URL to the binder grid.  // Includes the URL stored for the card's image.
            "'setName', c.set_name, 'rarity', c.rarity, "  // Includes set and rarity metadata for the printing.
            "'conditions', COALESCE(("  // Starts the array of conditions for the owned copies.
            "SELECT JSON_ARRAYAGG(JSON_OBJECT("  // Builds one JSON object per condition row.
            "'condition', o.card_condition, 'quantity', o.quantity)) "  // Includes the condition label and the owned quantity for that condition.
            "FROM collection AS o WHERE o.card_id = c.card_id AND o.quantity > 0"  // Selects only positive quantities belonging to this card.
            "), JSON_ARRAY())) "  // Uses an empty conditions array when the card has no owned copies.
            "FROM cards AS c WHERE c.card_id = " + cardId;  // Selects the single saved card matching the numeric route ID.

        if (mysql_query(db, sql.c_str()) != 0) {  // Sends the assembled SQL to MySQL and checks for an execution error.
            cerr << "Could not load card details: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        MYSQL_RES* result = mysql_store_result(db);  // Buffers the result returned by the previous SELECT so its rows can be read.
        if (result == nullptr) {  // Checks for failure to retrieve the query result.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        // Send the details as JSON, or return 404 if the card ID is missing.
        MYSQL_ROW row = mysql_fetch_row(result);  // Reads the first result row, or receives a null pointer if there are no rows.
        if (row != nullptr) {  // Checks whether the card query returned a row.
            response.set_content(row[0], "application/json");  // Sends the JSON text produced by MySQL from the first column.
        } else {  // Handles the alternative when the preceding condition was false.
            response.status = 404;  // Sets HTTP 404 because the requested record or matching entry was not found.
        }  

        mysql_free_result(result);  // Releases the buffered query result once its row data is no longer needed.
        mysql_close(db);  // Closes the MySQL connection and frees its client handle.
    });  

    // Save a new condition for a group of owned copies.
    server.Put(R"(/api/cards/([0-9]+)/condition)", [password](const httplib::Request& request, httplib::Response& response) {  // Registers the action for moving owned copies between condition labels.
        const string cardId = request.matches[1].str();  // Reads the numeric local card ID from the route's first capture group.

        // Read the old and new conditions from the request URL.
        if (!request.has_param("from") || !request.has_param("to")) {  // Requires both the current condition and the desired condition.
            response.set_content("Choose both conditions.", "text/plain");  // Sends the stated message to the browser as plain text.
            response.status = 400;  // Sets HTTP 400 because the request input failed validation.
            return;  
        }  

        const string oldCondition = request.get_param_value("from");  // Reads the condition whose quantity will be moved.
        const string newCondition = request.get_param_value("to");  // Reads the condition that will receive the copies.

        // Only these labels may be used in the SQL statements below.
        const auto isValidCondition = [](const string& condition) {  // Defines a helper to check the application's supported condition labels.
            return condition == "Unknown" || condition == "Near Mint" || condition == "Lightly Played" || condition == "Moderately Played" || condition == "Heavily Played" || condition == "Damaged";  // Accepts exactly one of the six listed labels, using case-sensitive comparisons.
        };  

        if (!isValidCondition(oldCondition) || !isValidCondition(newCondition) || oldCondition == newCondition) {  // Rejects unknown labels and a move to the current label.
            response.set_content("Choose a different valid condition.", "text/plain");  // Sends the stated message to the browser as plain text.
            response.status = 400;  // Sets HTTP 400 because the request input failed validation.
            return;  
        }  

        MYSQL* db = mysql_init(nullptr);  // Allocates a MySQL client handle before opening the connection.
        if (db == nullptr) {  // Handles failure to allocate the MySQL client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        if (!mysql_real_connect(db, "127.0.0.1", "root", password, "capstone", 3306, nullptr, 0)) {  // Connects to the local capstone MySQL database and enters this branch if the connection fails.
            cerr << "Could not connect to save condition: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            return;  
        }  

        // Roll back both changes if either statement fails.
        const auto failSave = [&](int status, const char* message) {  // Defines shared failure handling with access to this request's connection and response.
            mysql_rollback(db);  // Attempts to undo any pending changes in the transaction.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.set_content(message, "text/plain");  // Sends the failure reason selected by the caller as plain text.
            response.status = status;  // Applies the HTTP error status chosen by the caller.
        };  

        if (mysql_query(db, "START TRANSACTION") != 0) {  // Begins a transaction so the copy and delete can be treated as one update.
            failSave(500, "Could not start the condition update.");  // Closes out the failed transaction attempt and reports a server error.
            return;  
        }  

        // Copy the quantity to the new condition, adding to it if it already exists.
        const string moveSql =  // Builds an INSERT that copies the source quantity into the target condition.
            "INSERT INTO collection (card_id, card_condition, quantity) "  // Specifies the three columns in the destination collection row.
            "SELECT old_row.card_id, '" + newCondition + "', old_row.quantity "  // Copies the card ID and quantity while substituting the new condition label.
            "FROM collection AS old_row "  // Reads the source row from the collection table.
            "WHERE old_row.card_id = " + cardId +  // Matches the source row to this card.
            " AND old_row.card_condition = '" + oldCondition + "' "  // Limits the source to the validated old condition.
            "AND old_row.quantity > 0 "  // Moves only positive quantities.
            "ON DUPLICATE KEY UPDATE quantity = collection.quantity + old_row.quantity";  // Adds to the target quantity if the target condition row already exists.

        if (mysql_query(db, moveSql.c_str()) != 0) {  // Runs the first write and checks whether it failed.
            cerr << "Could not move condition quantity: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            failSave(500, "Could not save the condition.");  // Rolls back the move and reports the save failure.
            return;  
        }  

        if (mysql_affected_rows(db) == 0) {  // Checks whether the first write found any copies to move.
            failSave(404, "No owned copies were found under the old condition.");  // Rolls back and responds with 404 when the source has no owned copies.
            return;  
        }  

        // Remove the old group after its quantity has been moved.
        const string deleteSql = "DELETE FROM collection WHERE card_id = " + cardId + " AND card_condition = '" + oldCondition + "'";  // Builds the delete for just the original group of copies.

        if (mysql_query(db, deleteSql.c_str()) != 0 || mysql_commit(db) != 0) {  // Deletes the source row and commits both writes if the delete succeeds.
            cerr << "Could not finish the condition update: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            failSave(500, "Could not save the condition.");  // Attempts to roll back the condition move and reports a save failure.
            return;  
        }  

        mysql_close(db);  // Closes the MySQL connection and frees its client handle.
        response.set_content("Condition saved.", "text/plain");  // Sends the stated message to the browser as plain text.
    });  

    // Read the current card list from MySQL for My Cards and the binder picker.
    server.Get("/api/cards", [password](const httplib::Request&, httplib::Response& response) {  // Registers the database-backed card list used by My Cards and the binder picker.
        MYSQL* db = mysql_init(nullptr);  // Allocates a MySQL client handle before opening the connection.
        if (!db) {  // Handles failure to allocate the MySQL client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not initialize MySQL.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        if (!mysql_real_connect(db, "127.0.0.1", "root", password,  // Connects to the local capstone MySQL database and enters this branch if the connection fails.
                                "capstone", 3306, nullptr, 0)) {  // Uses the capstone schema on the standard MySQL port with default socket and client options.
            cerr << "Could not connect to load cards: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not load cards.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        // Let MySQL encode each card as JSON and sum its copies across conditions.
        const char* sql =  // Assembles the SQL from the following C++ string fragments.
            "SELECT JSON_OBJECT('cardId', c.card_id, 'pokemon', c.pokemon_name, "  // Begins a JSON object with the card ID and Pokémon name.
            "'imageUrl', c.image_url, 'quantity', COALESCE(("  // Adds the saved image and begins the calculation of total owned copies.
            "SELECT SUM(o.quantity) FROM collection AS o WHERE o.card_id = c.card_id"  // Sums all collection quantities for this card.
            "), 0)) "  // Uses zero if the card has no saved quantities.
            "FROM cards AS c ORDER BY c.card_id";  // Returns the card objects in local card ID order.

        MYSQL_RES* result = mysql_query(db, sql) == 0 ? mysql_store_result(db) : nullptr;  // Buffers the query result after a successful execution, otherwise leaves it null.
        if (!result) {  // Checks for a query or result retrieval failure.
            cerr << "Could not read cards: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not load cards.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        // Join the JSON rows into one array for the browser.
        string cardDetails = "[";  // Starts the JSON array that will contain the preformatted card objects.
        while (MYSQL_ROW row = mysql_fetch_row(result)) {  // Fetches one row per iteration and stops when MySQL returns no more rows.
            if (cardDetails.size() > 1) {  // Checks whether the array already contains a card.
                cardDetails += ",";  // Inserts a separator between objects.
            }  
            cardDetails += row[0];  // Appends the JSON text from the first result column.
        }  
        cardDetails += "]";  // Closes the JSON array, including when there were no cards.

        mysql_free_result(result);  // Releases the buffered query result once its row data is no longer needed.
        mysql_close(db);  // Closes the MySQL connection and frees its client handle.
        response.set_content(cardDetails, "application/json");  // Sends the assembled JSON array to the browser.
    });  

    // Serve the JavaScript file when the browser requests it.
    server.Get("/script.js", [](const httplib::Request&, httplib::Response& response) {  // Registers the URL the browser uses to request the application script.
        response.set_file_content("script.js", "text/javascript");  // Serves the local JavaScript file with its script content type.
    });  

    // Import a card from TCGdex and link it to the selected binder.
    server.Post("/api/binders/import-card", [password](const httplib::Request& request, httplib::Response& response) {  // Registers the endpoint that imports catalog metadata and saves ownership using MySQL.
        // Read the values in the same order as the MySQL procedure parameters.
        string values[] = {  // Collects the submitted fields in stored procedure parameter order.
            request.get_param_value("binderId"),  // Reads the destination binder ID, which may be zero for an ownership-only save.
            request.get_param_value("tcgdexId"),  // Reads the external printing ID from TCGdex.
            request.get_param_value("name"),  // Reads the card's display name.
            request.get_param_value("setName"),  // Reads the name of the set that contains the printing.
            request.get_param_value("cardNumber"),  // Reads the printing's collector number.
            request.get_param_value("rarity"),  // Reads the rarity supplied by the catalog.
            request.get_param_value("imageUrl"),  // Reads the image URL submitted for this printing.
            request.get_param_value("condition")  // Reads the selected condition or the instruction to keep the existing one.
        };  

        // Accept the same conditions offered in the pop-up.
        const string& condition = values[7];  // Refers to the eighth submitted value without copying it.
        if (condition != "Keep existing" && condition != "Unknown" && condition != "Near Mint" &&  // Starts rejecting any label outside the list, including a special Keep existing choice.
            condition != "Lightly Played" && condition != "Moderately Played" &&  // Continues the comparison against the two played-condition labels here.
            condition != "Heavily Played" && condition != "Damaged") {  // Completes the check against Heavily Played and Damaged.

            response.status = 400;  // Sets HTTP 400 because the request input failed validation.
            response.set_content("Choose a valid card condition.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        const string& binderId = values[0];  // Refers to the first submitted value as the destination binder ID.
        if (binderId.empty() || binderId.size() > 10 ||  // Rejects an empty binder ID or more than ten characters.
            binderId.find_first_not_of("0123456789") != string::npos ||  // Requires digits before attempting numeric conversion.
            stoll(binderId) > 2147483647 || // Binder ID 0 saves ownership without creating a binder link.  // Rejects values above the largest signed 32-bit integer while permitting zero.
            values[1].empty() || values[2].empty()) {  // Requires both the catalog printing ID and its display name.

            response.status = 400;  // Sets HTTP 400 because the request input failed validation.
            response.set_content("A valid binder, card ID, and card name are required.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        // Open a MySQL connection for this save request.
        MYSQL* db = mysql_init(nullptr);  // Allocates a MySQL client handle before opening the connection.
        if (!db) {  // Handles failure to allocate the MySQL client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not initialize MySQL.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        mysql_options(db, MYSQL_SET_CHARSET_NAME, "utf8mb4");  // Requests utf8mb4 so the submitted card metadata can contain Unicode.
        if (!mysql_real_connect(db, "127.0.0.1", "root", password, "capstone", 3306, nullptr, 0)) {  // Connects to the local capstone MySQL database and enters this branch if the connection fails.
            cerr << "Could not connect for card import: " << mysql_error(db) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(db);  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not connect to MySQL.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        // Use placeholders to pass the values to MySQL as data.
        const string sql = "CALL import_card_to_binder(?, ?, ?, ?, ?, ?, ?, ?)";  // Calls the stored procedure with eight placeholders for the submitted values.
        MYSQL_STMT* statement = mysql_stmt_init(db);  // Allocates a prepared-statement handle for this SQL operation.
        MYSQL_BIND parameters[8] = {};  // Initializes a separate MySQL binding descriptor per placeholder.
        unsigned long lengths[8] = {};  // Allocates one byte-count slot for each value so its address stays valid during execution.

        for (int index = 0; index < 8; ++index) {  // Sets up the eight bindings in procedure parameter order.
            lengths[index] = static_cast<unsigned long>(values[index].size());  // Computes this input's length in bytes.
            parameters[index].buffer_type = MYSQL_TYPE_STRING;  // Declares this bound value as text for MySQL.
            parameters[index].buffer = values[index].data();  // Points the parameter at the corresponding string's storage.
            parameters[index].buffer_length = lengths[index];  // Supplies the buffer size in bytes for this value.
            parameters[index].length = &lengths[index];  // Supplies the address of this value's actual length.
        }  

        const bool saved = statement && mysql_stmt_prepare(statement, sql.c_str(), static_cast<unsigned long>(sql.size())) == 0 && mysql_stmt_bind_param(statement, parameters) == 0 && mysql_stmt_execute(statement) == 0;  // Prepares the procedure call, binds the eight values, and runs it, stopping at the first failure.

        if (!saved) {  // Enters error logging or response handling when the stored procedure did not complete successfully.
            cerr << "Card import failed: "  // Writes a diagnostic to the server standard error stream.
                 << (statement ? mysql_stmt_error(statement) : mysql_error(db)) << '\n';  // Logs the statement error if a statement exists, otherwise logs the connection error.
        }  

        if (statement) {  // Checks whether the statement handle needs cleanup.
            mysql_stmt_close(statement);  // Releases the prepared-statement handle.
        }  
        mysql_close(db);  // Closes the MySQL connection and frees its client handle.

        if (!saved) {  // Returns an error response when the stored procedure failed.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not save the card to the binder.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

        response.set_content("Card saved to binder.", "text/plain");  // Sends the stated message to the browser as plain text.
    });  

    // Adds a card.
    server.Post("/api/cards", [&cards, password](const httplib::Request& request, httplib::Response& response) {  // Registers the manual add route with access to the shared card list and database password.
        string pokemonName = request.body; // Get the name of the Pokémon from the request body.  // Uses the raw request body as the Pokémon name.
        Card newCard{}; // Create a new Card object.  // Value-initializes a temporary Card before filling in its fields.
        newCard.pokemon = pokemonName; // Set the Pokémon name.  // Copies the submitted name into the card.
        newCard.quantity = 1; // Default quantity to 1.  // Sets one copy in the in-memory object. The INSERT below writes only the name to the cards table.

        // Ask the MySQL library to prepare a handle for this save.
        MYSQL* saveDb = mysql_init(nullptr);  // Allocates a MySQL client handle before opening the connection.

        // A null pointer means MySQL couldn't prepare the handle.
        if (saveDb == nullptr) {  // Handles failure to allocate the MySQL client handle.
            response.status = 500; // HTTP 500 tells the browser the server couldn't process the request.  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not initialize MySQL.", "text/plain");  // Sends the stated message to the browser as plain text.

            return;  
        }  

        // Connect to the local capstone database.
        if (mysql_real_connect(saveDb, "127.0.0.1", "root", password,  // Attempts to connect the save handle to the local MySQL server.
                            "capstone", 3306, nullptr, 0) == nullptr) {  // Uses the capstone database and default socket and client flags.
            cerr << "MySQL connection failed: " << mysql_error(saveDb) << '\n'; // Print the error in the terminal.  // Writes the MySQL error to the server log while the connection handle is still available.
            mysql_close(saveDb); // Release the MySQL handle.  // Closes the MySQL connection and frees its client handle.
            response.status = 500; // Tell the browser the request failed.  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not connect to MySQL.", "text/plain");  // Sends the stated message to the browser as plain text.
            return; 
        }  

        string insertSql = "INSERT INTO cards (pokemon_name) VALUES (?)"; // Store the SQL for adding a card.  // Defines a parameterized INSERT that creates the saved card record by name.

        MYSQL_STMT* insertStmt = mysql_stmt_init(saveDb); // Create a statement handle.  // Allocates the statement that will execute the manual card insert.
        if (insertStmt == nullptr) {  // Handles failure to allocate the statement.
            mysql_close(saveDb); // Close the connection.  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not create the insert statement.", "text/plain");  // Sends the stated message to the browser as plain text.
            return; 
        }  

        // Set up the Pokémon name for the ? in the SQL.
        unsigned long nameLength = static_cast<unsigned long>(pokemonName.size());  // Calculates the submitted name's length in bytes for MySQL.
        MYSQL_BIND nameParam{};  // Zero-initializes the descriptor for the name parameter.
        nameParam.buffer_type = MYSQL_TYPE_STRING;  // Tells MySQL to treat the parameter as text.
        nameParam.buffer = pokemonName.data();  // Points the binding at the submitted Pokémon name.
        nameParam.buffer_length = nameLength;  // Supplies the number of bytes the buffer contains.
        nameParam.length = &nameLength;  // Points to the field holding the actual input length.

        // Prepare the SQL, bind the name, and run the INSERT.
        if (mysql_stmt_prepare(insertStmt, insertSql.c_str(), static_cast<unsigned long>(insertSql.size())) != 0 || mysql_stmt_bind_param(insertStmt, &nameParam) != 0 || mysql_stmt_execute(insertStmt) != 0) {  // Stops at the first failure while preparing, binding, or executing the INSERT.
            cerr << "Could not save card: " << mysql_stmt_error(insertStmt) << '\n';  // Writes the prepared-statement error to the server log.
            mysql_stmt_close(insertStmt); // Release the statement.  // Releases the prepared-statement handle.
            mysql_close(saveDb); // Close the connection.  // Closes the MySQL connection and frees its client handle.
            response.status = 500;  // Sets HTTP 500 to report an internal server failure.
            response.set_content("Could not save the card.", "text/plain");  // Sends the stated message to the browser as plain text.
            return; 
        }  

        newCard.cardId = static_cast<int>(mysql_stmt_insert_id(insertStmt)); // Store the new card's ID.  // Reads the generated database ID into the in-memory card before closing the statement.
        mysql_stmt_close(insertStmt); // Release the statement handle.  // Releases the prepared-statement handle.
        mysql_close(saveDb); // Close the connection after saving.  // Closes the MySQL connection and frees its client handle.

        cards.push_back(newCard); // Add the new card to the inventory.  // Appends the saved card to the in-memory list.
        response.set_content("Card added", "text/plain"); // Respond with a confirmation message.  // Sends the stated message to the browser as plain text.
    });  
    
    // Updates a cards quantity.
    server.Put("/api/cards", [&cards, password](const httplib::Request& request, httplib::Response& response) {  // Registers the quantity update route with access to the shared list and database password.
        string ownershipData = request.body; // Get the ownership data from the request body.  // Reads the card ID and quantity from the raw request body.
        size_t separator = ownershipData.find('\n'); // Find the separator between the Pokémon name and the ownership status.  // Clarification: the newline separates the card ID from the requested quantity.

        if (separator == string::npos) { // If the separator is not found, return a bad request response.  // Rejects a body missing the newline separator.
            response.status = 400; // Bad Request  // Sets HTTP 400 because the request input failed validation.
            return;  
        }  

        string cardIdText = ownershipData.substr(0, separator); // Read the card ID before the newline.  // Copies the ID text before the separator.
        
        string quantityText = ownershipData.substr(separator + 1); // Extract the quantity after the newline.  // Copies the requested quantity text after the separator.
        
        if (quantityText.empty()) { // If the quantity is empty, return a bad request response.  // Rejects an empty quantity.
            response.status = 400; // Bad Request  // Sets HTTP 400 because the request input failed validation.
            return;  
        }  

        for (char character : quantityText) { // Check if the quantity contains only digits.  // Checks every character in the quantity before parsing it.
            if (!isdigit(static_cast<unsigned char>(character))) { // If a non-digit character is found, return a bad request response.  // Casts to unsigned char before isdigit so negative char values are handled correctly.
                response.status = 400; // Bad Request  // Sets HTTP 400 because the request input failed validation.
                return;  
            }  
        }  

        if (quantityText.length() > 3) { // If the quantity is too long (more than 3 digits), return a bad request response.  // Limits the validated quantity to three digits, which permits values from 0 to 999.
            response.status = 400; // Bad Request  // Sets HTTP 400 because the request input failed validation.
            return;  
        }  

        int quantity = stoi(quantityText); // Convert the quantity to an integer.  // Converts the digit string to the requested numeric quantity.

        // Validate the card ID before using it in the MySQL query.
        if (cardIdText.empty() || cardIdText.size() > 10 ||  // Requires a nonempty ID with at most ten characters.
            cardIdText.find_first_not_of("0123456789") != string::npos) {  // Rejects non-digits before including the ID in the query.
            response.status = 400;  // Sets HTTP 400 because the request input failed validation.
            response.set_content("Invalid card ID.", "text/plain");  // Sends the stated message to the browser as plain text.
            return;  
        }  

            // Open a connection to save the quantity.
            MYSQL* saveDb = mysql_init(nullptr);  // Allocates a MySQL client handle before opening the connection.

            if (saveDb == nullptr) {  // Handles failure to allocate the MySQL client handle.
                response.status = 500;  // Sets HTTP 500 to report an internal server failure.
                return;  
            }  

            // Count an unchanged quantity as a successful save.
            if (mysql_real_connect(saveDb, "127.0.0.1", "root", password, "capstone", 3306, nullptr, CLIENT_FOUND_ROWS) == nullptr) {  // Enables CLIENT_FOUND_ROWS to distinguish an unchanged existing quantity from a skipped write.
                cerr << "MySQL connection failed: " << mysql_error(saveDb) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
                mysql_close(saveDb);  // Closes the MySQL connection and frees its client handle.
                response.status = 500;  // Sets HTTP 500 to report an internal server failure.
                return;  
            }  

            const string savedCardId = cardIdText;  // Copies the validated ID for the SQL and in-memory lookup.
            const string newQuantity = to_string(quantity);  // Converts the validated quantity back to decimal text for the SQL expression.

             // Use the owned condition, or reuse the sole saved condition at zero copies.
            // A card with no saved condition starts under Unknown.
            const string updateSql =  // Builds the SQL that chooses a condition and sets its total to the requested quantity.
                "INSERT INTO collection (card_id, card_condition, quantity) "  // Names the collection fields written by the insert or update.
                "SELECT " + savedCardId + ", "  // Supplies the numeric card ID for the row.
                "COALESCE(MAX(CASE WHEN owned.quantity > 0 THEN owned.card_condition END), "  // Prefers the condition currently holding a positive quantity.
                "CASE WHEN COUNT(*) = 1 THEN MAX(owned.card_condition) END, 'Unknown'), "  // Uses the sole saved condition when applicable, with Unknown as the fallback.
                + newQuantity + " "  // Supplies the requested quantity as the third selected value.
                "FROM collection AS owned "  // Reads any previously saved condition rows from the collection.
                "WHERE owned.card_id = " + savedCardId + " "  // Limits those rows to this card.
                "HAVING COUNT(CASE WHEN owned.quantity > 0 THEN 1 END) <= 1 "  // Emits a row for the write only if at most one condition holds owned copies.
                "ON DUPLICATE KEY UPDATE quantity = " + newQuantity;  // Replaces the existing quantity when that card and condition key already exists.

            if (mysql_query(saveDb, updateSql.c_str()) != 0) {  // Executes the quantity update and checks for a database error.
                cerr << "Could not save quantity: " << mysql_error(saveDb) << '\n';  // Writes the MySQL error to the server log while the connection handle is still available.
                mysql_close(saveDb);  // Closes the MySQL connection and frees its client handle.
                response.status = 500;  // Sets HTTP 500 to report an internal server failure.
                return;  
            }  

            // Skip the save when multiple owned conditions exist.
            if (mysql_affected_rows(saveDb) == 0) {  // Detects that the SQL skipped the write because multiple conditions hold copies.
                mysql_close(saveDb);  // Closes the MySQL connection and frees its client handle.
                response.set_content("This card has copies in multiple conditions.", "text/plain");  // Sends the stated message to the browser as plain text.
                response.status = 409;  // Sets HTTP 409 because the request conflicts with the current collection state.
                return;  
            }  

            mysql_close(saveDb);  // Closes the MySQL connection and frees its client handle.

            // Update the Home list if this card is already loaded there.
            for (Card& card : cards) {  // Visits the in-memory card entries by reference so a change updates the vector.
                if (to_string(card.cardId) == savedCardId) {  // Compares the current entry's local ID with the ID validated from the request.
                    card.quantity = quantity;  // Mirrors the saved quantity in memory.
                    break;  // Stops looking after updating the matching entry.
                }  
            }  

            response.set_content("Quantity updated", "text/plain");  // Sends the stated message to the browser as plain text.

    });  

    // Removes a card.
    server.Delete("/api/cards", [&cards](const httplib::Request& request, httplib::Response& response) {  // Registers the name-based deletion route, which works on the in-memory card list.
        string pokemonName = request.body; // Get the name of the Pokémon to remove from the request body.  // Reads the target Pokémon name from the request body.

        for (int i = 0; i < cards.size(); i++) {  // Searches the in-memory vector by index.
            if (cards[i].pokemon == pokemonName) {  // Checks for an exact name match.
                cards.erase(cards.begin() + i); // Remove the card from the inventory.  // Erases the first matching entry from the vector. This handler performs no database write.
                response.set_content("Card removed", "text/plain"); // Respond with a confirmation message.  // Sends the stated message to the browser as plain text.
                return;  
            }  
        }  
        
        response.status = 404; // Not Found if the Pokémon name is not in the inventory.  // Sets HTTP 404 because the requested record or matching entry was not found.

    });  

    server.listen("0.0.0.0", 8080); // Start the server on localhost:8080  // Clarification: this listens on port 8080 on all IPv4 interfaces.


    return 0;  // Reports successful program termination after the listen call returns.
    
}  