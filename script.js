
const myBindersButton = document.getElementById("my-binders-button");  // References the page element with the ID my-binders-button.
const binderList = document.getElementById("binder-list");  // References the page element with the ID binder-list.
const newBinderForm = document.getElementById("new-binder-form");  // References the page element with the ID new-binder-form.

// Clear the online search so the binder covers are visible right away.
myBindersButton.addEventListener("click", function() {  // Switches to the binder view when the navigation button is clicked.
    const searchInput = document.getElementById("catalog-search");  // References the page element with the ID catalog-search.
    searchInput.value = "";  // Clears the input field.
    searchInput.dispatchEvent(new Event("input"));  // Fires the input handler so clearing the field also clears catalog results.
    document.getElementById("my-cards-filter").hidden = true;  // Hides the my-cards-filter section for the current view.
    newBinderForm.hidden = false; // Show the binder name field and create button.
    document.getElementById("home-guide").hidden = true; // Hide Home directions when leaving Home.
    loadBinders();  // Fetches the current binder names from the server.
});

// On startup, this can also open the first saved binder.
async function loadBinders(openFirst = false) {  // Loads binder navigation and optionally opens the first binder.
    
    binderList.textContent = ""; // Clear the old list so clicking twice won't duplicate the names.

    try {  // Starts the operation whose failures are handled below.
        // Ask the C++ route for the same JSON you saw in the browser.
        const response = await fetch("/api/binders");  // Requests the latest saved binder list from the app server.
        if (!response.ok) {  // Handles an HTTP failure response before using the response body as success data.
            throw new Error("Could not load binders.");  // Passes the failure to the surrounding error handler.
        }

        const binders = await response.json(); // Convert the JSON response into an array of binder objects.

        for (const binder of binders) {  // Builds one navigation item per returned binder.
            // Create a list item to hold this binder's button.
            const item = document.createElement("li");  // Creates a detached li element for this part of the interface.

            // Display the saved binder name on a clickable button.
            const binderButton = document.createElement("button");  // Creates a detached button element for this part of the interface.
            binderButton.type = "button";  // Makes this a regular button so it does not submit a form.
            binderButton.textContent = binder.name;  // Labels the button with the binder's saved name.

            // Load the cards for the binder the user selected.
            binderButton.addEventListener("click", async function() {  // Opens this binder when its button is clicked.
                // Clear the online search so the selected binder's grid can show.
                const searchInput = document.getElementById("catalog-search");  // References the page element with the ID catalog-search.
                searchInput.value = "";  // Clears the input field.
                searchInput.dispatchEvent(new Event("input"));  // Notifies the input handler that the field was reset.

                try {  // Starts the operation whose failures are handled below.
                    // Use the selected binder's ID to request its saved cards.
                    const response = await fetch(`/api/binders/${binder.binderId}/cards`);  // Requests the cards linked to this binder using its database ID.

                    // Stop if the server couldn't load the cards.
                    if (!response.ok) {  // Handles an HTTP failure response before using the response body as success data.
                        throw new Error(`Could not load binder cards (HTTP ${response.status}).`);  // Passes the failure to the surrounding error handler.
                    }

                    // Read the selected binder's cards and display them in the grid.
                    const binderCards = await response.json();  // Parses the linked cards from the JSON response.
                    renderCards(binderCards, binder.binderId);  // Renders the binder grid in binder mode so each card can be unlinked.
                } catch (error) {  // Handles failures thrown during the preceding operation.
                    // Show the error in the browser console.
                    console.error(error.message);  // Logs diagnostic details in the browser console.
                }
            });

            // Place the button inside the list item, then display the item.
            item.appendChild(binderButton);  // Inserts binderButton into its parent element.
            binderList.appendChild(item);  // Inserts item into its parent element.
        }

        // Reuse the binder button to load its cards and Add to binder picker.
        if (openFirst) {  // Checks whether the caller asked to open the first binder.
            binderList.querySelector("button")?.click();  // Clicks the first binder button if the list contains one.
        }
    } catch (error) {  // Handles failures thrown during the preceding operation.
        binderList.textContent = error.message;  // Shows the caught error in the relevant part of the page.
    }
}

// Load the full collection and display it in the existing card grid.
async function loadMyCards(ownedOnly = false) {  // Loads all saved card records or just printings with positive quantities.
    try {  // Starts the operation whose failures are handled below.
        const response = await fetch("/api/cards");  // Requests the app's saved card records.

        if (!response.ok) {  // Handles an HTTP failure response before using the response body as success data.
            throw new Error("Could not load My Cards.");  // Passes the failure to the surrounding error handler.
        }

        const cards = await response.json();  // Parses the JSON response into cards.
        const visibleCards = ownedOnly ? cards.filter(card => card.quantity > 0) : cards; // My Cards shows printings with at least one owned copy.
        renderCards(visibleCards);  // Renders the cards without a binder ID.
        filterMyCards();  // Reapplies the current My Cards text filter to the new grid.

    } catch (error) {  // Handles failures thrown during the preceding operation.
        alert(error.message);  // Shows the failure message to the user in a browser alert.
    }
}

// Clear the search and binder controls before opening the full collection.
document.getElementById("my-cards-button").addEventListener("click", function() {  // Switches to the owned-card view when My Cards is clicked.
    document.getElementById("my-cards-filter").hidden = false;  // Shows the my-cards-filter section for the current view.
    newBinderForm.hidden = true; // Hide the binder form when leaving My Binders.
    document.getElementById("home-guide").hidden = true; // Hide the Home panel and newest sets when opening My Cards.
    const searchInput = document.getElementById("catalog-search");  // References the page element with the ID catalog-search.
    searchInput.value = "";  // Clears the input field.
    searchInput.dispatchEvent(new Event("input"));  // Notifies the input handler that the field was reset.

    binderList.replaceChildren();  // Clears binder navigation before switching to My Cards.
    loadMyCards(true);  // Requests the owned-only view.
});

// Display the cards returned by either the inventory or the selected binder.
function renderCards(cards, binderId = null) {  // Builds the saved-card grid, enabling unlink controls when a binder ID is supplied.
    const cardList = document.getElementById("card-list");  // References the page element with the ID card-list.

    // Clear the previous cards before drawing the new ones.
    cardList.replaceChildren();  // Removes the previous cards before rendering a new list.

    // Create the card elements for each card in the inventory.
    for (let i = 0; i < cards.length; i++) {  // Uses one grid slot for each card record.
        console.log(cards[i].pokemon); // Print each card name in the console.    
        
        const cardImage = document.createElement("img"); // Create a new image element to hold the card's image.
        cardImage.addEventListener("error", function() {  // Handles an image that fails to load.
            cardImage.classList.add("missing-image"); // Add a class to the image element if the image file is missing.
        });

        // Use the saved online image when available, or the local image for older cards.
        cardImage.src = cards[i].imageUrl || "images/" + cards[i].pokemon + ".png";  // Uses the saved image URL when available, otherwise uses a local image named after the Pokémon.
        cardImage.alt = cards[i].pokemon; // Set the alt text for the image to the card's name.
        cardImage.className = "card-image"; // Apply the card image styling.

        const cardSlot = document.createElement("div"); //Create a container for this cards image and checkbox.
        cardSlot.className = "card-slot"; // Apply the card slot styling.
        cardSlot.dataset.pokemon = cards[i].pokemon.toLowerCase(); // Store the card's name in lowercase in the card slot's dataset for search filtering.
        cardList.appendChild(cardSlot); // Add the completed slot to the pages card list.
         
        const cardCheckbox = document.createElement("input"); // Create a new input element to hold the ownership checkbox.
        cardCheckbox.className = "ownership-checkbox"; // Apply the ownership checkbox styling.
        cardCheckbox.type = "checkbox"; // Set the input type to checkbox.
        cardCheckbox.checked = cards[i].quantity > 0; // Set the checkbox to checked if the card quantity is greater than 0, otherwise set it to unchecked.


        // Add an event listener to the checkbox to handle changes in ownership status.
        cardCheckbox.addEventListener("change", function() {  // Updates the saved quantity when the ownership checkbox changes.
            const quantity = cardCheckbox.checked ? 1: 0; // Set the quantity to 1 if the checkbox is checked, otherwise set it to 0.

            fetch("/api/cards", {  // Sends the ownership change to the quantity endpoint.
                method: "PUT", // Use the PUT method to send data to the server.
                body: cards[i].cardId + "\n" + quantity // Send the card ID and checkbox quantity.
            }).then(function(response) {  // Handles the HTTP response when the request resolves.
                if (!response.ok) {  // Handles an HTTP failure response before using the response body as success data.
                    throw new Error("The card could not be updated."); // Throw an error if the server response is not OK.
                }

                quantityInput.value = quantity; // Update the quantity input value to match the checkbox state.
                
        }).catch(function(error) {  // Handles errors from the request or response callback.
            alert(error.message); // Alert the user if there was an error updating the card.
        });
            console.log(cards[i].pokemon, cardCheckbox.checked) // Display the card name and whether the checkbox is checked in the console.

        });

        cardSlot.appendChild(cardCheckbox); // Place the checkbox inside this cards slot.

        // Put the card image in a button so users can open details by mouse or keyboard.
        const cardDetailsButton = document.createElement("button");  // Creates a clickable button around the card image.
        cardDetailsButton.type = "button";  // Makes this a regular button so it does not submit a form.
        cardDetailsButton.className = "card-details-button"; // Style the image button without a border.
        cardDetailsButton.setAttribute("aria-label", `View details for ${cards[i].pokemon}`);  // Gives the image button an accessible name with the Pokémon's name.
        cardDetailsButton.appendChild(cardImage);  // Places the image inside the details button.

        // Load the selected card's saved details before opening the window.
        cardDetailsButton.addEventListener("click", async function() {  // Loads the saved printing and its collection conditions on click.
            const detailsDialog = document.getElementById("card-details-dialog");  // References the page element with the ID card-details-dialog.
            const detailsName = document.getElementById("card-details-name");  // References the page element with the ID card-details-name.
            const detailsSet = document.getElementById("card-details-set");  // References the page element with the ID card-details-set.
            const detailsRarity = document.getElementById("card-details-rarity");  // References the page element with the ID card-details-rarity.
            const detailsCondition = document.getElementById("card-details-condition");  // References the page element with the ID card-details-condition.
            const detailsStatus = document.getElementById("card-details-status");  // References the page element with the ID card-details-status.
            const card = cards[i];  // Keeps the clicked card available while details are loading.

            // Request the saved details using the card's database ID.
            try {  // Starts the operation whose failures are handled below.
                const response = await fetch(`/api/cards/${card.cardId}/details`);  // Requests saved metadata and conditions using the local card ID.
                if (!response.ok) {  // Handles an HTTP failure response before using the response body as success data.
                    throw new Error(`Could not load card details (HTTP ${response.status}).`);  // Passes the failure to the surrounding error handler.
                }

                const details = await response.json();  // Parses the saved-card details returned by the app.
                detailsName.textContent = details.pokemon;  // Displays the value from details.pokemon.
                detailsSet.textContent = details.setName ?? "Not recorded";  // Shows the set name or a fallback if MySQL returned no value.
                detailsRarity.textContent = details.rarity ?? "Not recorded";  // Shows the rarity or a fallback if MySQL returned no value.

                // Clear the previous card's condition controls.
                detailsCondition.replaceChildren();  // Clears the condition controls from the previously opened card.
                detailsStatus.textContent = "";  // Clears any previous save status.

                const conditionOptions = [  // Defines the condition choices offered in each dropdown.
                    "Unknown", "Near Mint", "Lightly Played",  // Lists the first three supported condition labels.
                    "Moderately Played", "Heavily Played", "Damaged"  // Lists the remaining supported condition labels.
                ];

                if (details.conditions.length === 0) {  // Checks whether the card has any condition groups with owned copies.
                    detailsCondition.textContent = "No owned copies";  // Shows the text “No owned copies” in this element.
                }

                // Give each group of owned copies its own dropdown and Save button.
                for (const entry of details.conditions) {  // Builds one row for each condition group returned by the server.
                    const row = document.createElement("p");  // Creates a detached p element for this part of the interface.
                    const label = document.createElement("label");  // Creates a detached label element for this part of the interface.
                    label.textContent = `${entry.condition} (${entry.quantity} copies) `;  // Labels the dropdown with the group's current condition and copy count.

                    const select = document.createElement("select");  // Creates the dropdown for the replacement condition.
                    for (const condition of conditionOptions) {  // Adds every allowed label to the dropdown.
                        const option = document.createElement("option");  // Creates a detached option element for this part of the interface.
                        option.value = condition;  // Stores the value that will be sent to the server.
                        option.textContent = condition;  // Shows the same condition label to the user.
                        select.appendChild(option);  // Inserts option into its parent element.
                    }
                    select.value = entry.condition;  // Selects the condition currently assigned to this group.
                    label.appendChild(select);  // Nests the dropdown in the label to associate the controls.

                    const saveButton = document.createElement("button");  // Creates a detached button element for this part of the interface.
                    saveButton.type = "button";  // Makes this a regular button so it does not submit a form.
                    saveButton.textContent = "Save";  // Shows the text “Save” in this element.
                    saveButton.disabled = true;  // Starts with saving disabled because the condition is unchanged.

                    // Enable Save when the user chooses a different condition.
                    select.addEventListener("change", function() {  // Reacts when the user changes this control.
                        saveButton.disabled = select.value === entry.condition;  // Enables Save only after the user selects a different condition.
                    });

                    saveButton.addEventListener("click", async function() {  // Saves the move from this row's condition to the selected condition.
                        // Pause all condition edits while MySQL moves the copies.
                        const controls = detailsCondition.querySelectorAll("select, button");  // Finds all condition controls so a second move cannot start during this save.
                        controls.forEach(function(control) {  // Applies the following update to every matching control.
                            control.disabled = true;  // Temporarily disables this control while the operation is pending.
                        });
                        detailsStatus.textContent = "Saving condition…";  // Shows the text “Saving condition…” in this element.

                        try {  // Starts the operation whose failures are handled below.
                            const params = new URLSearchParams({  // Encodes the source and destination conditions as query parameters.
                                from: entry.condition,  // Identifies the condition group whose copies should move.
                                to: select.value  // Supplies the selected destination condition.
                            });
                            const response = await fetch(  // Waits for the HTTP request defined by the arguments below.
                                `/api/cards/${card.cardId}/condition?${params}`,  // Builds the condition endpoint URL using the local card ID and encoded conditions.
                                { method: "PUT" }  // Sends the change as an HTTP PUT request.
                            );

                            if (!response.ok) {  // Handles an HTTP failure response before using the response body as success data.
                                const message = await response.text();  // Reads the response body as plain text.
                                throw new Error(message || `Could not save condition (HTTP ${response.status}).`);  // Uses the server's explanation if available and falls back to the HTTP status.
                            }

                            // Reload the details so merged groups show the saved quantities.
                            if (detailsDialog.open && row.isConnected) {  // Checks that the dialog is still visible and the original row is still attached.
                                cardDetailsButton.click();  // Reopens the saved-card handler to refresh the condition groups in place.
                            }
                        } catch (error) {  // Handles failures thrown during the preceding operation.
                            if (row.isConnected) {  // Updates the error UI only if this row still belongs to the dialog.
                                detailsStatus.textContent = error.message;  // Shows the caught error in the relevant part of the page.
                                controls.forEach(function(control) {  // Applies the following update to every matching control.
                                    control.disabled = false;  // Re-enables the control after the operation finishes.
                                });
                                detailsCondition.querySelectorAll("select").forEach(function(dropdown) {  // Iterates over every condition dropdown after restoring the controls.
                                    dropdown.dispatchEvent(new Event("change"));  // Rechecks whether each row's Save button should be enabled.
                                });
                            }
                        }
                    });

                    row.append(label, " ", saveButton);  // Puts the label, dropdown, and Save button on the same row.
                    detailsCondition.appendChild(row);  // Inserts row into its parent element.
                }
            } catch (error) {  // Handles failures thrown during the preceding operation.
                // Clear the previous card's details and show the request error.
                detailsName.textContent = card.pokemon;  // Shows the known card name if the details request failed.
                detailsSet.textContent = "";  // Clears set information that could belong to a previously viewed card.
                detailsRarity.textContent = "";  // Clears rarity information that could belong to a previously viewed card.
                detailsCondition.textContent = "";  // Removes any condition controls left from an earlier card.
                detailsStatus.textContent = error.message;  // Shows the caught error in the relevant part of the page.
            }

            // Open on the first click. A save refreshes the window in place.
            if (!detailsDialog.open) {  // Checks whether the modal is already open during a refresh.
                detailsDialog.showModal();  // Opens the card details as a modal.
            }
        });

        // Place the image button inside this card's slot.
        cardSlot.appendChild(cardDetailsButton);  // Inserts cardDetailsButton into its parent element.

        const quantityInput = document.createElement("input"); // Create a new input element to hold the quantity input.
        quantityInput.type = "number"; // Set the input type to quantity.
        quantityInput.min = 0; // Set the minimum value for the quantity input to 0.
        quantityInput.max = 999; // Set the maximum value for the quantity input to 999.
        quantityInput.required = true; // Make the quantity input a required field.
        quantityInput.value = cards[i].quantity; // Set the initial value of the quantity input to the card's current quantity.
        cardSlot.appendChild(quantityInput); // Place the quantity input inside this cards slot.
        
        // Show the remove button when the user has opened a saved binder.
        if (binderId !== null) {  // Adds a removal button only when rendering cards in a particular binder.
            const removeButton = document.createElement("button");  // Creates a detached button element for this part of the interface.
            removeButton.type = "button";  // Makes this a regular button so it does not submit a form.
            removeButton.textContent = "Remove from binder";  // Shows the text “Remove from binder” in this element.
            cardSlot.appendChild(removeButton);  // Inserts removeButton into its parent element.

            removeButton.addEventListener("click", async function() {  // Removes the link for this card and binder when clicked.
                removeButton.disabled = true;  // Prevents a second removal request while the first is running.

                try {  // Starts the operation whose failures are handled below.
                    // Delete the link between this binder and this card.
                    const response = await fetch(  // Waits for the HTTP request defined by the arguments below.
                        `/api/binders/${binderId}/cards/${cards[i].cardId}`,  // Identifies the specific link using the binder and card IDs.
                        { method: "DELETE" }  // Uses DELETE to remove the binder link.
                    );

                    if (!response.ok) {  // Handles an HTTP failure response before using the response body as success data.
                        throw new Error(`Could not remove the card (HTTP ${response.status}).`);  // Passes the failure to the surrounding error handler.
                    }

                    // Remove the card from the grid after MySQL saves the change.
                    cardSlot.remove();  // Removes the slot from the displayed binder after the server confirms the unlink.
                } catch (error) {  // Handles failures thrown during the preceding operation.
                    alert(error.message);  // Shows the failure message to the user in a browser alert.
                    removeButton.disabled = false;  // Makes removal available again after the error.
                }
            });
        }

        quantityInput.addEventListener("change", function() {  // Saves a typed quantity when the number field changes.
            if (!quantityInput.checkValidity()) { // Check if the input value is valid invalid.  // Checks the number input against its required, minimum, and maximum constraints.
                quantityInput.reportValidity(); // Show the validation message if the input value is invalid.
                return; // Stop the function from continuing if the input value is not valid.
            }

            console.log(quantityInput.value); // Display the new quantity value in the console.

            fetch("/api/cards", {  // Sends the typed quantity to the app's update endpoint.
                method: "PUT", // Use the PUT method to send data to the server.
                body: cards[i].cardId + "\n" + quantityInput.value // Send the card ID and typed quantity.
            }).then(function(response) {  // Handles the HTTP response when the request resolves.
                if (!response.ok) {  // Handles an HTTP failure response before using the response body as success data.
                    throw new Error("The quantity could not be updated."); // Throw an error if the server response is not OK.
                }

                cardCheckbox.checked = quantityInput.value > 0; // Update the checkbox state based on the new quantity value.

            }).catch(function(error) {  // Handles errors from the request or response callback.
                alert(error.message); // Alert the user if there was an error updating the quantity.
            });
        });

        }
    }

    // Find the online search form, its text box, and the results area.
    const catalogSearchForm = document.getElementById("catalog-search-form");  // References the page element with the ID catalog-search-form.
    const catalogSearchInput = document.getElementById("catalog-search");  // References the page element with the ID catalog-search.
    const catalogSearchResults = document.getElementById("catalog-search-results");  // References the page element with the ID catalog-search-results.

    // Clear the online results and restore the saved grid when the search box is empty.
    catalogSearchInput.addEventListener("input", function() {  // Listens for catalog input changes so an empty search can clear its results.
        if (catalogSearchInput.value.trim() === "") {  // Checks whether the field is empty after trimming whitespace.
            catalogSearchResults.replaceChildren();  // Removes the previous catalog results when the field is cleared.
        }
    });

    catalogSearchForm.addEventListener("submit", async function(event) {  // Runs the online catalog lookup when the form is submitted.
        event.preventDefault(); // Keep the page from refreshing when Search is clicked.

        const name = catalogSearchInput.value.trim();  // Trims extra whitespace from the submitted card name.
        if (name === "") {  // Detects a blank search before making a request.
            catalogSearchResults.textContent = "Enter a Pokémon name.";  // Shows the text “Enter a Pokémon name.” in this element.
            return;
        }

        // Encode the name so spaces and special characters work in the URL.
        const searchUrl = "/api/catalog/search?name=" + encodeURIComponent(name);  // Encodes the name in the app's catalog proxy URL.
        catalogSearchResults.textContent = "Searching…";  // Shows the text “Searching…” in this element.

        try {  // Starts the operation whose failures are handled below.
            // Ask the online catalog for matching cards.
            const response = await fetch(searchUrl);  // Requests matching printings from the app server.
            if (!response.ok) {  // Handles an HTTP failure response before using the response body as success data.
                throw new Error("Search failed with status " + response.status);  // Passes the failure to the surrounding error handler.
            }

            // Read the results and show up to five printings with their card IDs.
            const cards = await response.json();  // Parses the matching printing records from the catalog response.
            // Clear the "Searching…" message before showing the results.
            catalogSearchResults.textContent = "";  // Removes the searching message before displaying the outcome.

            if (cards.length === 0) {  // Checks whether the catalog returned any matches.
                catalogSearchResults.textContent = "No matching cards found.";  // Shows the text “No matching cards found.” in this element.
                return;
            }

            const ownership = await fetch("/api/collection/owned-ids", { cache: "no-store" });  // Requests current ownership without using a cached response.
            if (!ownership.ok) {  // Handles an HTTP failure response before using the response body as success data.
                throw new Error("Could not load collection ownership.");  // Passes the failure to the surrounding error handler.
            }
            const ownedIds = new Set(await ownership.json());  // Stores owned printing IDs in a Set for membership checks.
            if (catalogSearchInput.value.trim() !== name) {  // Detects when the text has changed since the request started.
                return;  // Exits before rendering cards for an outdated search term.
            }
            catalogSearchResults.replaceChildren();  // Clears the results container before inserting the new cards.

            for (const card of cards) {  // Builds one result tile for each matching printing.
                const tile = document.createElement("div");  // Creates a detached div element for this part of the interface.
                const choose = document.createElement("button");  // Creates a detached button element for this part of the interface.
                choose.type = "button";  // Makes this a regular button so it does not submit a form.
                choose.textContent = "Choose card";  // Shows the text “Choose card” in this element.
                choose.addEventListener("click", function() {  // Opens the catalog details when Choose card is clicked.
                    openCatalogCard(card, function() {  // Passes a callback that refreshes the result list after a save.
                        catalogSearchForm.requestSubmit();  // Resubmits the current search to refresh the ownership indicators.
                    }, ownedIds.has(card.id));  // Uses the current ownership set to decide whether this is a binder-link-only operation.
                });

                if (card.image) {  // Checks whether the catalog supplied an image base URL.
                    const image = document.createElement("img");  // Creates a detached img element for this part of the interface.
                    image.src = `${card.image}/low.webp`;  // Requests the smaller WebP thumbnail from the catalog.
                    image.alt = card.name;  // Uses the Pokémon name as the image alternative text.
                    image.loading = "lazy";  // Lets the browser defer loading thumbnails until they are near the viewport.
                    image.addEventListener("error", function() { image.remove(); });  // Handles a thumbnail or logo that fails to load.
                    image.addEventListener("click", function() { choose.click(); });  // Makes the image open the same details as the Choose card button.
                    tile.appendChild(image);  // Inserts image into its parent element.
                }

                const label = document.createElement("span");  // Creates a detached span element for this part of the interface.
                label.textContent = `${card.name} (${card.id})`;  // Shows the name alongside the external printing ID.
                tile.append(label, choose);  // Adds the listed elements to this container.

                // Look up the printing's set and rarity before saving it from search.
                const status = document.createElement("small");  // Creates a detached small element for this part of the interface.
                status.setAttribute("role", "status");  // Makes changes to this tile's status text available to assistive technology.
                tile.appendChild(status);  // Inserts status into its parent element.
                addCardOwnershipControl(tile, card, ownedIds, async function() {  // Adds the ownership toggle and supplies a callback to load full metadata when needed.
                    const response = await fetch(`/api/catalog/card?id=${encodeURIComponent(card.id)}`);  // Gets the full TCGdex record using the encoded external ID.
                    if (!response.ok) {  // Handles an HTTP failure response before using the response body as success data.
                        throw new Error("Could not load the card details.");  // Passes the failure to the surrounding error handler.
                    }
                    const details = await response.json();  // Parses the JSON response into details.
                    return {  // Returns the metadata needed for an ownership-only import.
                        setName: details.set?.name ?? "",  // Uses the catalog set name when present.
                        cardNumber: details.localId ?? "",  // Uses the printing's local collector number when present.
                        rarity: details.rarity ?? ""  // Uses the supplied printing rarity when present.
                    };
                }, function() {  // Starts the callback for a successful ownership change.
                    status.textContent = "";  // Clears the previous per-card status on successful ownership change.
                }, function(message) {  // Starts the callback used to display an ownership error.
                    status.textContent = message;  // Shows the ownership error in the tile's status element.
                });

                catalogSearchResults.appendChild(tile);  // Inserts the finished print-specific tile into the search results.
            }

        } catch (error) {  // Handles failures thrown during the preceding operation.
            // Show the user a message and log the error for troubleshooting.
            catalogSearchResults.textContent = "Could not search the online catalog.";  // Shows the text “Could not search the online catalog.” in this element.
            console.error(error);  // Logs diagnostic details in the browser console.
        }
    });

// Load six sets for Home or more when browsing the catalog.
async function loadNewestSets(limit = 6) {  // Loads the newest six sets by default or uses the limit passed by the caller.
    const newestSets = document.getElementById("newest-sets");  // References the page element with the ID newest-sets.
    newestSets.textContent = "Loading newest sets…";  // Shows the text “Loading newest sets…” in this element.

    try {  // Starts the operation whose failures are handled below.
        const response = await fetch("/api/catalog/sets");  // Requests the release-ordered set list from the app's catalog endpoint.
        if (!response.ok) {  // Handles an HTTP failure response before using the response body as success data.
            throw new Error("Could not load the newest sets.");  // Passes the failure to the surrounding error handler.
        }

        const sets = await response.json();  // Parses the returned set records.
        newestSets.replaceChildren();  // Removes the previous contents of this element.

        // Keep the newest-first order returned by the server.
        for (const set of sets.slice(0, limit)) {  // Displays only the requested number of sets from the start of the ordered list.
            // Use a button so the set can be opened with a mouse or keyboard.
            const tile = document.createElement("button");  // Creates a detached button element for this part of the interface.
            tile.type = "button";  // Makes this a regular button so it does not submit a form.

            tile.addEventListener("click", function() {  // Wires the set tile to open that set's card dialog.
                openSetCards(set);  // Opens the card list for the selected set.
            });

            // Show the set logo when the catalog provides one.
            if (set.logo) {  // Adds a logo only when the catalog returned a logo URL.
                const logo = document.createElement("img");  // Creates a detached img element for this part of the interface.
                logo.src = `${set.logo}.webp`;  // Requests the set logo in WebP format.
                logo.alt = "";  // Uses empty alternative text because the set name is also displayed on the tile.
                logo.addEventListener("error", function() {  // Handles a thumbnail or logo that fails to load.
                    logo.remove();  // Removes the failed image and leaves the text label available.
                });
                tile.appendChild(logo);  // Inserts logo into its parent element.
            }

            const title = document.createElement("strong");  // Creates a detached strong element for this part of the interface.
            title.textContent = set.name;  // Displays the value from set.name.
            tile.appendChild(title);  // Inserts title into its parent element.

            const count = document.createElement("span");  // Creates a detached span element for this part of the interface.
            count.textContent = `${set.cardCount.total} cards in set`;  // Displays the catalog's total card count for the set.
            tile.appendChild(count);  // Inserts count into its parent element.

            newestSets.appendChild(tile);  // Inserts tile into its parent element.
        }
        filterSets();  // Reapplies the set-name filter after replacing the tiles.
    } catch (error) {  // Handles failures thrown during the preceding operation.
        newestSets.textContent = error.message;  // Shows the caught error in the relevant part of the page.
    }
}

// Open the full set list and clear any previously opened binder or search.
document.getElementById("sets-button").addEventListener("click", function() {  // Switches the interface to the full set browser.
    document.getElementById("my-cards-filter").hidden = true;  // Hides the my-cards-filter section for the current view.
    document.getElementById("sets-filter").hidden = false;  // Shows the set-name filter for this view.
    newBinderForm.hidden = true; // Hide the binder form when leaving My Binders.
    const searchInput = document.getElementById("catalog-search");  // References the page element with the ID catalog-search.
    searchInput.value = "";  // Clears the input field.
    searchInput.dispatchEvent(new Event("input"));  // Notifies the input handler that the field was reset.

    binderList.replaceChildren();  // Removes the previous contents of this element.
    document.getElementById("card-list").replaceChildren();  // Clears any previously rendered saved-card grid.

    document.getElementById("home-guide").hidden = false;  // Shows the home-guide section for the current view.
    document.getElementById("home-guide").querySelector("ol").hidden = true;  // Hides the Home instructions while keeping the shared set panel visible.
    document.getElementById("sets-heading").textContent = "Browse Sets";  // Labels the shared section for browsing all sets.

    loadNewestSets(Infinity); // An unlimited slice displays all the sets returned by the server.
});

loadNewestSets();  // Loads the default newest sets for the initial Home view.

// Display the cards in the selected set.
async function openSetCards(set) {  // Opens the card list for the selected set and checks collection progress.
    const dialog = document.getElementById("set-cards-dialog");  // References the page element with the ID set-cards-dialog.
    const title = document.getElementById("set-cards-title");  // References the page element with the ID set-cards-title.
    const status = document.getElementById("set-cards-status");  // References the page element with the ID set-cards-status.
    const list = document.getElementById("set-cards-list");  // References the page element with the ID set-cards-list.

    title.textContent = set.name;  // Displays the value from set.name.
    list.replaceChildren();  // Clears any card rows left by a previously opened set.
    status.textContent = "Loading cards…";  // Shows the text “Loading cards…” in this element.
    // Keep the set pop-up open when refreshing after a save.
    if (!dialog.open) {  // Checks whether the dialog needs to be opened.
        dialog.showModal();  // Shows the dialog as a modal.
    }

    try {  // Starts the operation whose failures are handled below.
        const response = await fetch(`/api/catalog/set?id=${encodeURIComponent(set.id)}`);  // Fetches the English set record by its encoded TCGdex ID.
        if (!response.ok) {  // Handles an HTTP failure response before using the response body as success data.
            throw new Error("Could not load the cards in this set.");  // Passes the failure to the surrounding error handler.
        }

        // Show the artwork, number, and name for each card in the set.
        const details = await response.json();  // Parses the set record, including its list of cards.

        for (const card of details.cards) {  // Builds one list item per printing in this set.
            const item = document.createElement("li");  // Creates a detached li element for this part of the interface.

            item.dataset.cardId = card.id; // Keep the printing ID so we can match this tile to the owned IDs.

            // Load thumbnails as the user scrolls through the set.
            if (card.image) {  // Adds a thumbnail only when the catalog returned an image URL.
                const image = document.createElement("img");  // Creates a detached img element for this part of the interface.
                image.src = `${card.image}/low.webp`;  // Builds the URL for the printing's low-resolution WebP image.
                image.alt = "";  // Treats the thumbnail as decorative because the adjacent button names the card.
                image.loading = "lazy";  // Lets the browser defer loading thumbnails until they are near the viewport.
                
                image.addEventListener("error", function() {  // Handles a thumbnail or logo that fails to load.
                    image.remove();  // Removes the failed thumbnail while keeping the card button.
                });

                item.appendChild(image);  // Inserts image into its parent element.
            }

            // Open Card Details by clicking the card name.
            const label = document.createElement("button");  // Creates a detached button element for this part of the interface.
            label.type = "button";  // Makes this a regular button so it does not submit a form.
            label.className = "set-card-details-link";  // Applies the set-card-details-link styling hook.
            label.textContent = `#${card.localId} ${card.name}`;  // Labels the card button with its set number and name.
            label.addEventListener("click", function() {  // Opens this printing's catalog details when the name button is clicked.
                openCatalogCard(card, function() {  // Opens the printing details and refreshes the set after a save.
                    if (dialog.open) {  // Checks that the set dialog is still open before refreshing it.
                        openSetCards(set);  // Reloads the set cards and progress after the save.
                    }
                }, item.querySelector(".set-card-owned") !== null);  // Uses the rendered ownership badge to decide whether the dialog should preserve ownership.
            });
            item.appendChild(label);  // Inserts label into its parent element.
            item.querySelector("img")?.addEventListener("click", function() {  // Adds a click shortcut to the image when it exists.
                label.click();  // Opens details through the same handler used by the name button.
            });

            list.appendChild(item);  // Inserts item into its parent element.
        }

        // Read the latest ownership data and match it to this set's card IDs.
        const ownedResponse = await fetch("/api/collection/owned-ids", { cache: "no-store" });  // Fetches the latest owned printing IDs from the app server.

        if (!ownedResponse.ok) {  // Handles an HTTP failure response before using the response body as success data.
            status.textContent = `${details.cards.length} cards · Could not load collection progress`;  // Leaves the card list visible while reporting that progress could not be loaded.
            return;
        }

        const ownedIds = new Set(await ownedResponse.json());  // Converts the returned owned IDs into a Set for fast lookup.

        function showSetProgress() {  // Defines the progress display so it can be updated after ownership changes.
            const count = details.cards.filter(card => ownedIds.has(card.id)).length;  // Counts the printings in this set whose IDs are marked owned.
            status.textContent = `${count} of ${details.cards.length} collected`;  // Shows how many of the set's distinct printings are owned.
        }

        // Use the same ownership button as the card search grid.
        const cardsById = new Map(details.cards.map(card => [card.id, card]));  // Indexes set cards by printing ID to pair each rendered item with its data.
        for (const item of list.children) {  // Adds ownership controls to the already-rendered set list items.
            const card = cardsById.get(item.dataset.cardId);  // Looks up the printing represented by this list item.
            addCardOwnershipControl(item, card, ownedIds, function() {  // Adds an ownership toggle that can get its metadata from the set response.
                return {  // Starts the metadata object returned to the caller.
                    setName: details.name ?? set.name,  // Uses the full set record's name if present and falls back to the set tile's name.
                    cardNumber: card.localId ?? "",  // Includes the collector number when the set listing provides it.
                    rarity: ""  // Leaves rarity empty because this set listing does not provide it here.
                };
            }, showSetProgress, function(message) {  // Updates set progress after a successful toggle and starts the error callback.
                status.textContent = message;  // Displays the value from message.
            });
        }
        showSetProgress();  // Shows the initial count after adding the ownership controls.
    } catch (error) {  // Handles failures thrown during the preceding operation.
        status.textContent = error.message;  // Shows the caught error in the relevant part of the page.
    }
}

// Open Card Details from a search result or the set grid.
async function openCatalogCard(card, onSaved, linkOnly = false) {  // Opens catalog details and prepares a binder import, optionally keeping existing ownership.
    // Find the fields in the existing Card Details pop-up.
    const dialog = document.getElementById("card-details-dialog");  // References the page element with the ID card-details-dialog.
    const detailsName = document.getElementById("card-details-name");  // References the page element with the ID card-details-name.
    const detailsSet = document.getElementById("card-details-set");  // References the page element with the ID card-details-set.
    const detailsRarity = document.getElementById("card-details-rarity");  // References the page element with the ID card-details-rarity.
    const detailsCondition = document.getElementById("card-details-condition");  // References the page element with the ID card-details-condition.
    const detailsStatus = document.getElementById("card-details-status");  // References the page element with the ID card-details-status.

    // Clear the previous card's details before opening the pop-up.
    detailsName.textContent = card.name;  // Displays the value from card.name.
    detailsSet.textContent = "";  // Clears any set name from a previously opened card.
    detailsRarity.textContent = "";  // Clears any rarity from a previously opened card.
    detailsCondition.replaceChildren();  // Removes the condition rows from the prior details view.
    detailsStatus.textContent = "Loading card details…";  // Shows the text “Loading card details…” in this element.

    dialog.showModal();  // Opens the shared details dialog before the network requests finish.

    try {  // Starts the operation whose failures are handled below.
        // Ask TCGdex for the details of the selected printing.
        const response = await fetch(`/api/catalog/card?id=${encodeURIComponent(card.id)}`);  // Requests the full external printing record through the app server.

        if (!response.ok) {  // Handles an HTTP failure response before using the response body as success data.
            throw new Error("Could not load the card details.");  // Passes the failure to the surrounding error handler.
        }

        const details = await response.json();  // Parses the JSON response into details.
        detailsSet.textContent = details.set?.name ?? "Unknown";  // Displays the value from details.set.
        // Ask our C++ server for the binders saved in MySQL.
        const binderResponse = await fetch("/api/binders");  // Loads the user's binders for the destination dropdown.

        if (!binderResponse.ok) {  // Handles an HTTP failure response before using the response body as success data.
            throw new Error("Could not load your binders.");  // Passes the failure to the surrounding error handler.
        }

        const binders = await binderResponse.json();  // Parses the JSON response into binders.
        const binderControls = document.getElementById("catalog-binder-controls");  // References the page element with the ID catalog-binder-controls.
        const binderPicker = document.getElementById("catalog-binder-picker");  // References the page element with the ID catalog-binder-picker.
        const saveButton = document.getElementById("catalog-save-button");  // References the page element with the ID catalog-save-button.
        // An owned card can be linked to a binder without changing its condition.
        const conditionPicker = document.getElementById("catalog-card-condition");  // References the page element with the ID catalog-card-condition.
        conditionPicker.disabled = linkOnly;  // Disables condition editing when this action is only linking an already-owned printing.

        // Replace the click handler each time a new printing is previewed.
        saveButton.onclick = async function() {  // Replaces the Save handler so it uses this card's details.
            if (!binderPicker.value) {  // Checks whether a required field still has no selection.
                detailsStatus.textContent = "Choose a binder first.";  // Shows the text “Choose a binder first.” in this element.
                return;
            }

            // Send the binder ID and card details using the names C++ expects.
            const formData = new URLSearchParams({  // Builds the URL-encoded fields expected by the import endpoint.
                binderId: binderPicker.value,  // Sends the selected binder's database ID.
                tcgdexId: card.id,  // Sends the exact TCGdex printing ID.
                name: details.name ?? card.name,  // Prefers the name in the details response and falls back to the summary name.
                setName: details.set?.name ?? "",  // Includes the catalog set name when available.
                cardNumber: details.localId ?? "",  // Includes the collector number when available.
                rarity: details.rarity ?? "",  // Includes the catalog rarity when available.
                imageUrl: card.image ? `${card.image}/low.webp` : "",  // Sends the thumbnail URL if one can be built.
                condition: linkOnly ? "Keep existing" : conditionPicker.value  // Keeps the current condition in link-only mode or sends the selected condition.
            });

            // Prevent a second click while the save is in progress.
            saveButton.disabled = true;  // Temporarily disables this control while the operation is pending.
            detailsStatus.textContent = "Saving card…";  // Shows the text “Saving card…” in this element.

            try {  // Starts the operation whose failures are handled below.
                const saveResponse = await fetch("/api/binders/import-card", {  // Submits the catalog import to the app server.
                    method: "POST",  // Uses the HTTP POST method for this request.
                    body: formData  // Sends the encoded form data as the request body.
                });
                const message = await saveResponse.text();  // Reads the response body as plain text.

                if (!saveResponse.ok) {  // Handles an HTTP failure response before using the response body as success data.
                    throw new Error(message);  // Passes the failure to the surrounding error handler.
                }

                detailsStatus.textContent = message;  // Displays the server's successful save message.
                onSaved?.(); // Refresh the set grid after MySQL confirms the save.
            } catch (error) {  // Handles failures thrown during the preceding operation.
                detailsStatus.textContent = error.message;  // Shows the caught error in the relevant part of the page.
            } finally {  // Runs the cleanup after either success or failure.
                saveButton.disabled = false;  // Re-enables the control after the operation finishes.
            }
        };

        // Remove options from the last preview and list the saved binders.
        binderPicker.replaceChildren(new Option("Choose a binder", ""));  // Replaces stale options and starts with a placeholder choice.

        for (const binder of binders) {  // Adds one destination option for each saved binder.
            binderPicker.add(new Option(binder.name, binder.binderId));  // Uses each binder name as the label and its database ID as the option value.
        }

        // Show the picker for this preview and hide it when the pop-up closes.
        if (dialog.open) {  // Checks that the dialog stayed open while the card and binder data loaded.
            binderControls.hidden = false;  // Sets this control group visibility for the current view.
            dialog.addEventListener("close", function() {  // Registers cleanup for the catalog-only controls when the dialog closes.
                binderControls.hidden = true;  // Sets this control group visibility for the current view.
            }, { once: true });  // Removes this close listener automatically after it fires once.
        }

        detailsRarity.textContent = details.rarity ?? "Unknown";  // Displays the value from details.rarity.
        detailsStatus.textContent = "";  // Clears old text from this element.

    } catch (error) {  // Handles failures thrown during the preceding operation.
        detailsStatus.textContent = error.message;  // Shows the caught error in the relevant part of the page.
    }
}

// Save the binder name and refresh the binder covers.
newBinderForm.addEventListener("submit", async function(event) {  // Handles creation of a new binder without navigating away.
    event.preventDefault();  // Keeps the browser from navigating on form submission.

    const nameInput = document.getElementById("new-binder-name");  // References the page element with the ID new-binder-name.
    const status = document.getElementById("new-binder-status");  // References the page element with the ID new-binder-status.
    const createButton = newBinderForm.querySelector("button");  // Finds the first {3} control in button.
    const name = nameInput.value.trim();  // Trims surrounding whitespace before checking the requested name.

    if (!name) {  // Rejects a blank binder name after trimming.
        status.textContent = "Enter a binder name.";  // Shows the text “Enter a binder name.” in this element.
        nameInput.focus();  // Moves focus back to the name input so the user can correct it.
        return;
    }

    createButton.disabled = true;  // Temporarily disables this control while the operation is pending.
    status.textContent = "Creating binder…";  // Shows the text “Creating binder…” in this element.

    try {  // Starts the operation whose failures are handled below.
        const response = await fetch("/api/binders", {  // Posts the requested binder name to the app's binder endpoint.
            method: "POST",  // Uses the HTTP POST method for this request.
            body: new URLSearchParams({ name })  // Encodes the name as a form field for the request body.
        });
        const message = await response.text();  // Reads the response body as plain text.

        if (!response.ok) {  // Handles an HTTP failure response before using the response body as success data.
            throw new Error(message || "Could not create the binder.");  // Passes the failure to the surrounding error handler.
        }

        newBinderForm.reset();  // Clears the completed form after the server confirms creation.
        status.textContent = "Binder created.";  // Shows the text “Binder created.” in this element.
        if (!newBinderForm.hidden) {  // Refreshes the binder list only if the binder form is still visible.
            await loadBinders();  // Waits for the binder list to reload so the new binder appears.
        }
    } catch (error) {  // Handles failures thrown during the preceding operation.
        status.textContent = error.message;  // Shows the caught error in the relevant part of the page.
    } finally {  // Runs the cleanup after either success or failure.
        createButton.disabled = false;  // Re-enables the control after the operation finishes.
    }
});

// Mark a printing owned or unowned without changing its binder links.
function addCardOwnershipControl(tile, card, ownedIds, getMetadata, onChange, onError) {  // Adds an accessible ownership toggle to a catalog or set card tile.
    const badge = document.createElement("span");  // Creates a detached span element for this part of the interface.
    const corner = document.createElement("button");  // Creates a detached button element for this part of the interface.
    corner.type = "button";  // Makes this a regular button so it does not submit a form.
    corner.className = "set-card-check";  // Applies the corner-button styling used by the card grids.
    corner.setAttribute("aria-label", `Owned: ${card.name}`);  // Names the toggle for screen readers using the card's name.

    function showOwnership(owned) {  // Keeps the icon, pressed state, and text badge in sync.
        corner.textContent = owned ? "✓" : "□";  // Uses a check mark for owned and an empty box for missing.
        corner.setAttribute("aria-pressed", String(owned));  // Exposes the toggle state to assistive technology.
        badge.className = owned ? "set-card-owned" : "set-card-missing";  // Switches the badge styling to match the current ownership state.
        badge.textContent = owned ? "Owned" : "Missing";  // Displays the value from owned.
    }

    showOwnership(ownedIds.has(card.id));  // Draws the initial state using the current set of owned printing IDs.
    corner.addEventListener("click", async function() {  // Runs the ownership change when the user activates the toggle.
        const wasOwned = ownedIds.has(card.id);  // Records the initial state to choose the request and update the UI later.
        corner.disabled = true;  // Temporarily disables this control while the operation is pending.

        try {  // Starts the operation whose failures are handled below.
            let response;  // Holds the response from either ownership request.
            if (wasOwned) {  // Uses the branch for a printing that was owned before this click.
                const params = new URLSearchParams({ tcgdexId: card.id });  // Encodes the catalog printing ID for the unowned endpoint.
                response = await fetch(`/api/collection/mark-unowned?${params}`, { method: "PUT" });  // Asks the server to zero the saved ownership quantities for this printing.
            } else {  // Handles the alternate state.
                const metadata = await getMetadata();  // Obtains the metadata required to save the card if it is being marked owned.
                response = await fetch("/api/binders/import-card", {  // Uses the import endpoint to add the printing to the collection.
                    method: "POST",  // Uses the HTTP POST method for this request.
                    body: new URLSearchParams({  // Builds a URL-encoded request body from the following fields.
                        binderId: "0",  // Uses binder ID zero so ownership can be saved without adding a binder link.
                        tcgdexId: card.id,  // Sends the external TCGdex ID of the printing being marked owned.
                        name: card.name,  // Sends the printing name for the saved card record.
                        ...metadata,  // Adds the set name, collector number, and rarity returned by the metadata callback.
                        imageUrl: card.image ? `${card.image}/low.webp` : "",  // Sends a thumbnail URL when the catalog supplied an image base URL.
                        condition: "Unknown"  // Uses Unknown as the condition for this new ownership entry.
                    })
                });
            }

            if (!response.ok) {  // Handles an HTTP failure response before using the response body as success data.
                throw new Error(await response.text() || "Could not update ownership.");  // Uses the server's error message when available.
            }

            if (wasOwned) {  // Uses the branch for a printing that was owned before this click.
                ownedIds.delete(card.id);  // Removes the printing ID locally after the server confirms it was marked unowned.
            } else {  // Handles the alternate state.
                ownedIds.add(card.id);  // Adds the printing ID locally after the server confirms the import.
            }
            showOwnership(!wasOwned);  // Redraws the ownership indicator to show the confirmed new state.
            onChange();  // Invokes the caller's refresh callback, such as updating set progress.
        } catch (error) {  // Handles failures thrown during the preceding operation.
            onError(error.message);  // Passes the error to the caller so it can display it in the relevant status area.
        } finally {  // Runs the cleanup after either success or failure.
            corner.disabled = false;  // Re-enables the control after the operation finishes.
        }
    });

    tile.append(badge, corner);  // Adds the visible badge and button to the card tile.
}

// Filter the visible tiles as the user types.
const setsFilterInput = document.getElementById("sets-filter-input");  // References the page element with the ID sets-filter-input.
const myCardsFilterInput = document.getElementById("my-cards-filter-input");  // References the page element with the ID my-cards-filter-input.

function filterSets() {  // Filters the currently rendered set tiles by their displayed names.
    const query = setsFilterInput.value.trim().toLowerCase();  // Normalizes the typed query so matching ignores case and surrounding spaces.
    for (const tile of document.querySelectorAll("#newest-sets > button")) {  // Visits each set button in the shared set section.
        const name = tile.querySelector("strong").textContent.toLowerCase();  // Reads the visible set title in lowercase.
        tile.hidden = !name.includes(query);  // Hides tiles whose names do not contain the query.
    }
}

function filterMyCards() {  // Filters the saved-card grid by Pokémon name.
    const query = myCardsFilterInput.value.trim().toLowerCase();  // Normalizes the typed query for case-insensitive name matching.
    for (const tile of document.querySelectorAll("#card-list > .card-slot")) {  // Visits the card slots currently in the saved-card grid.
        tile.hidden = !tile.dataset.pokemon.includes(query);  // Compares the query to the lowercase name stored on each slot.
    }
}

setsFilterInput.addEventListener("input", filterSets);  // Updates the set grid on each edit to the filter field.
myCardsFilterInput.addEventListener("input", filterMyCards);  // Updates the card grid on each edit to the filter field.

