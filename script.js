
const myBindersButton = document.getElementById("my-binders-button");
const binderList = document.getElementById("binder-list");
const newBinderForm = document.getElementById("new-binder-form");

// Clear the online search so the binder covers are visible right away.
myBindersButton.addEventListener("click", function() {
    const searchInput = document.getElementById("catalog-search");
    searchInput.value = "";
    searchInput.dispatchEvent(new Event("input"));
    document.getElementById("my-cards-filter").hidden = true;
    newBinderForm.hidden = false; // Show the binder name field and create button.
    document.getElementById("home-guide").hidden = true; // Hide Home directions when leaving Home.
    loadBinders();
});

// On startup, this can also open the first saved binder.
async function loadBinders(openFirst = false) {
    
    binderList.textContent = ""; // Clear the old list so clicking twice won't duplicate the names.

    try {
        // Ask the C++ route for the same JSON you saw in the browser.
        const response = await fetch("/api/binders");
        if (!response.ok) {
            throw new Error("Could not load binders.");
        }

        const binders = await response.json(); // Convert the JSON response into an array of binder objects.

        for (const binder of binders) {
            // Create a list item to hold this binder's button.
            const item = document.createElement("li");

            // Display the saved binder name on a clickable button.
            const binderButton = document.createElement("button");
            binderButton.type = "button";
            binderButton.textContent = binder.name;

            // Load the cards for the binder the user selected.
            binderButton.addEventListener("click", async function() {
                // Clear the online search so the selected binder's grid can show.
                const searchInput = document.getElementById("catalog-search");
                searchInput.value = "";
                searchInput.dispatchEvent(new Event("input"));

                try {
                    // Use the selected binder's ID to request its saved cards.
                    const response = await fetch(`/api/binders/${binder.binderId}/cards`);

                    // Stop if the server couldn't load the cards.
                    if (!response.ok) {
                        throw new Error(`Could not load binder cards (HTTP ${response.status}).`);
                    }

                    // Read the selected binder's cards and display them in the grid.
                    const binderCards = await response.json();
                    renderCards(binderCards, binder.binderId);
                } catch (error) {
                    // Show the error in the browser console.
                    console.error(error.message);
                }
            });

            // Place the button inside the list item, then display the item.
            item.appendChild(binderButton);
            binderList.appendChild(item);
        }

        // Reuse the binder button to load its cards and Add to binder picker.
        if (openFirst) {
            binderList.querySelector("button")?.click();
        }
    } catch (error) {
        binderList.textContent = error.message;
    }
}

// Load the full collection and display it in the existing card grid.
async function loadMyCards(ownedOnly = false) {
    try {
        const response = await fetch("/api/cards");

        if (!response.ok) {
            throw new Error("Could not load My Cards.");
        }

        const cards = await response.json();
        const visibleCards = ownedOnly ? cards.filter(card => card.quantity > 0) : cards; // My Cards shows printings with at least one owned copy.
        renderCards(visibleCards);
        filterMyCards();

    } catch (error) {
        alert(error.message);
    }
}

// Clear the search and binder controls before opening the full collection.
document.getElementById("my-cards-button").addEventListener("click", function() {
    document.getElementById("my-cards-filter").hidden = false;
    newBinderForm.hidden = true; // Hide the binder form when leaving My Binders.
    document.getElementById("home-guide").hidden = true; // Hide the Home panel and newest sets when opening My Cards.
    const searchInput = document.getElementById("catalog-search");
    searchInput.value = "";
    searchInput.dispatchEvent(new Event("input"));

    binderList.replaceChildren();
    loadMyCards(true);
});

// Display the cards returned by either the inventory or the selected binder.
function renderCards(cards, binderId = null) {
    const cardList = document.getElementById("card-list");

    // Clear the previous cards before drawing the new ones.
    cardList.replaceChildren();

    // Create the card elements for each card in the inventory.
    for (let i = 0; i < cards.length; i++) {
        console.log(cards[i].pokemon); // Print each card name in the console.    
        
        const cardImage = document.createElement("img"); // Create a new image element to hold the card's image.
        cardImage.addEventListener("error", function() {
            cardImage.classList.add("missing-image"); // Add a class to the image element if the image file is missing.
        });

        // Use the saved online image when available, or the local image for older cards.
        cardImage.src = cards[i].imageUrl || "images/" + cards[i].pokemon + ".png";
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
        cardCheckbox.addEventListener("change", function() {
            const quantity = cardCheckbox.checked ? 1: 0; // Set the quantity to 1 if the checkbox is checked, otherwise set it to 0.

            fetch("/api/cards", {
                method: "PUT", // Use the PUT method to send data to the server.
                body: cards[i].cardId + "\n" + quantity // Send the card ID and checkbox quantity.
            }).then(function(response) {
                if (!response.ok) {
                    throw new Error("The card could not be updated."); // Throw an error if the server response is not OK.
                }

                quantityInput.value = quantity; // Update the quantity input value to match the checkbox state.
                
        }).catch(function(error) {
            alert(error.message); // Alert the user if there was an error updating the card.
        });
            console.log(cards[i].pokemon, cardCheckbox.checked) // Display the card name and whether the checkbox is checked in the console.

        });

        cardSlot.appendChild(cardCheckbox); // Place the checkbox inside this cards slot.

        // Put the card image in a button so users can open details by mouse or keyboard.
        const cardDetailsButton = document.createElement("button");
        cardDetailsButton.type = "button";
        cardDetailsButton.className = "card-details-button"; // Style the image button without a border.
        cardDetailsButton.setAttribute("aria-label", `View details for ${cards[i].pokemon}`);
        cardDetailsButton.appendChild(cardImage);

        // Load the selected card's saved details before opening the window.
        cardDetailsButton.addEventListener("click", async function() {
            const detailsDialog = document.getElementById("card-details-dialog");
            const detailsName = document.getElementById("card-details-name");
            const detailsSet = document.getElementById("card-details-set");
            const detailsRarity = document.getElementById("card-details-rarity");
            const detailsCondition = document.getElementById("card-details-condition");
            const detailsStatus = document.getElementById("card-details-status");
            const card = cards[i];

            // Request the saved details using the card's database ID.
            try {
                const response = await fetch(`/api/cards/${card.cardId}/details`);
                if (!response.ok) {
                    throw new Error(`Could not load card details (HTTP ${response.status}).`);
                }

                const details = await response.json();
                detailsName.textContent = details.pokemon;
                detailsSet.textContent = details.setName ?? "Not recorded";
                detailsRarity.textContent = details.rarity ?? "Not recorded";

                // Clear the previous card's condition controls.
                detailsCondition.replaceChildren();
                detailsStatus.textContent = "";

                const conditionOptions = [
                    "Unknown", "Near Mint", "Lightly Played",
                    "Moderately Played", "Heavily Played", "Damaged"
                ];

                if (details.conditions.length === 0) {
                    detailsCondition.textContent = "No owned copies";
                }

                // Give each group of owned copies its own dropdown and Save button.
                for (const entry of details.conditions) {
                    const row = document.createElement("p");
                    const label = document.createElement("label");
                    label.textContent = `${entry.condition} (${entry.quantity} copies) `;

                    const select = document.createElement("select");
                    for (const condition of conditionOptions) {
                        const option = document.createElement("option");
                        option.value = condition;
                        option.textContent = condition;
                        select.appendChild(option);
                    }
                    select.value = entry.condition;
                    label.appendChild(select);

                    const saveButton = document.createElement("button");
                    saveButton.type = "button";
                    saveButton.textContent = "Save";
                    saveButton.disabled = true;

                    // Enable Save when the user chooses a different condition.
                    select.addEventListener("change", function() {
                        saveButton.disabled = select.value === entry.condition;
                    });

                    saveButton.addEventListener("click", async function() {
                        // Pause all condition edits while MySQL moves the copies.
                        const controls = detailsCondition.querySelectorAll("select, button");
                        controls.forEach(function(control) {
                            control.disabled = true;
                        });
                        detailsStatus.textContent = "Saving condition…";

                        try {
                            const params = new URLSearchParams({
                                from: entry.condition,
                                to: select.value
                            });
                            const response = await fetch(
                                `/api/cards/${card.cardId}/condition?${params}`,
                                { method: "PUT" }
                            );

                            if (!response.ok) {
                                const message = await response.text();
                                throw new Error(message || `Could not save condition (HTTP ${response.status}).`);
                            }

                            // Reload the details so merged groups show the saved quantities.
                            if (detailsDialog.open && row.isConnected) {
                                cardDetailsButton.click();
                            }
                        } catch (error) {
                            if (row.isConnected) {
                                detailsStatus.textContent = error.message;
                                controls.forEach(function(control) {
                                    control.disabled = false;
                                });
                                detailsCondition.querySelectorAll("select").forEach(function(dropdown) {
                                    dropdown.dispatchEvent(new Event("change"));
                                });
                            }
                        }
                    });

                    row.append(label, " ", saveButton);
                    detailsCondition.appendChild(row);
                }
            } catch (error) {
                // Clear the previous card's details and show the request error.
                detailsName.textContent = card.pokemon;
                detailsSet.textContent = "";
                detailsRarity.textContent = "";
                detailsCondition.textContent = "";
                detailsStatus.textContent = error.message;
            }

            // Open on the first click. A save refreshes the window in place.
            if (!detailsDialog.open) {
                detailsDialog.showModal();
            }
        });

        // Place the image button inside this card's slot.
        cardSlot.appendChild(cardDetailsButton);

        const quantityInput = document.createElement("input"); // Create a new input element to hold the quantity input.
        quantityInput.type = "number"; // Set the input type to quantity.
        quantityInput.min = 0; // Set the minimum value for the quantity input to 0.
        quantityInput.max = 999; // Set the maximum value for the quantity input to 999.
        quantityInput.required = true; // Make the quantity input a required field.
        quantityInput.value = cards[i].quantity; // Set the initial value of the quantity input to the card's current quantity.
        cardSlot.appendChild(quantityInput); // Place the quantity input inside this cards slot.
        
        // Show the remove button when the user has opened a saved binder.
        if (binderId !== null) {
            const removeButton = document.createElement("button");
            removeButton.type = "button";
            removeButton.textContent = "Remove from binder";
            cardSlot.appendChild(removeButton);

            removeButton.addEventListener("click", async function() {
                removeButton.disabled = true;

                try {
                    // Delete the link between this binder and this card.
                    const response = await fetch(
                        `/api/binders/${binderId}/cards/${cards[i].cardId}`,
                        { method: "DELETE" }
                    );

                    if (!response.ok) {
                        throw new Error(`Could not remove the card (HTTP ${response.status}).`);
                    }

                    // Remove the card from the grid after MySQL saves the change.
                    cardSlot.remove();
                } catch (error) {
                    alert(error.message);
                    removeButton.disabled = false;
                }
            });
        }

        quantityInput.addEventListener("change", function() {
            if (!quantityInput.checkValidity()) { // Check if the input value is valid invalid.
                quantityInput.reportValidity(); // Show the validation message if the input value is invalid.
                return; // Stop the function from continuing if the input value is not valid.
            }

            console.log(quantityInput.value); // Display the new quantity value in the console.

            fetch("/api/cards", {
                method: "PUT", // Use the PUT method to send data to the server.
                body: cards[i].cardId + "\n" + quantityInput.value // Send the card ID and typed quantity.
            }).then(function(response) {
                if (!response.ok) {
                    throw new Error("The quantity could not be updated."); // Throw an error if the server response is not OK.
                }

                cardCheckbox.checked = quantityInput.value > 0; // Update the checkbox state based on the new quantity value.

            }).catch(function(error) {
                alert(error.message); // Alert the user if there was an error updating the quantity.
            });
        });

        }
    }

    // Find the online search form, its text box, and the results area.
    const catalogSearchForm = document.getElementById("catalog-search-form");
    const catalogSearchInput = document.getElementById("catalog-search");
    const catalogSearchResults = document.getElementById("catalog-search-results");

    // Clear the online results and restore the saved grid when the search box is empty.
    catalogSearchInput.addEventListener("input", function() {
        if (catalogSearchInput.value.trim() === "") {
            catalogSearchResults.replaceChildren();
        }
    });

    catalogSearchForm.addEventListener("submit", async function(event) {
        event.preventDefault(); // Keep the page from refreshing when Search is clicked.

        const name = catalogSearchInput.value.trim();
        if (name === "") {
            catalogSearchResults.textContent = "Enter a Pokémon name.";
            return;
        }

        // Encode the name so spaces and special characters work in the URL.
        const searchUrl = "/api/catalog/search?name=" + encodeURIComponent(name);
        catalogSearchResults.textContent = "Searching…";

        try {
            // Ask the online catalog for matching cards.
            const response = await fetch(searchUrl);
            if (!response.ok) {
                throw new Error("Search failed with status " + response.status);
            }

            // Read the results and show up to five printings with their card IDs.
            const cards = await response.json();
            // Clear the "Searching…" message before showing the results.
            catalogSearchResults.textContent = "";

            if (cards.length === 0) {
                catalogSearchResults.textContent = "No matching cards found.";
                return;
            }

            const ownership = await fetch("/api/collection/owned-ids", { cache: "no-store" });
            if (!ownership.ok) {
                throw new Error("Could not load collection ownership.");
            }
            const ownedIds = new Set(await ownership.json());
            if (catalogSearchInput.value.trim() !== name) {
                return;
            }
            catalogSearchResults.replaceChildren();

            for (const card of cards) {
                const tile = document.createElement("div");
                const choose = document.createElement("button");
                choose.type = "button";
                choose.textContent = "Choose card";
                choose.addEventListener("click", function() {
                    openCatalogCard(card, function() {
                        catalogSearchForm.requestSubmit();
                    }, ownedIds.has(card.id));
                });

                if (card.image) {
                    const image = document.createElement("img");
                    image.src = `${card.image}/low.webp`;
                    image.alt = card.name;
                    image.loading = "lazy";
                    image.addEventListener("error", function() { image.remove(); });
                    image.addEventListener("click", function() { choose.click(); });
                    tile.appendChild(image);
                }

                const label = document.createElement("span");
                label.textContent = `${card.name} (${card.id})`;
                tile.append(label, choose);

                // Look up the printing's set and rarity before saving it from search.
                const status = document.createElement("small");
                status.setAttribute("role", "status");
                tile.appendChild(status);
                addCardOwnershipControl(tile, card, ownedIds, async function() {
                    const response = await fetch(`/api/catalog/card?id=${encodeURIComponent(card.id)}`);
                    if (!response.ok) {
                        throw new Error("Could not load the card details.");
                    }
                    const details = await response.json();
                    return {
                        setName: details.set?.name ?? "",
                        cardNumber: details.localId ?? "",
                        rarity: details.rarity ?? ""
                    };
                }, function() {
                    status.textContent = "";
                }, function(message) {
                    status.textContent = message;
                });

                catalogSearchResults.appendChild(tile);
            }

        } catch (error) {
            // Show the user a message and log the error for troubleshooting.
            catalogSearchResults.textContent = "Could not search the online catalog.";
            console.error(error);
        }
    });

// Load six sets for Home or more when browsing the catalog.
async function loadNewestSets(limit = 6) {
    const newestSets = document.getElementById("newest-sets");
    newestSets.textContent = "Loading newest sets…";

    try {
        const response = await fetch("/api/catalog/sets");
        if (!response.ok) {
            throw new Error("Could not load the newest sets.");
        }

        const sets = await response.json();
        newestSets.replaceChildren();

        // Keep the newest-first order returned by the server.
        for (const set of sets.slice(0, limit)) {
            // Use a button so the set can be opened with a mouse or keyboard.
            const tile = document.createElement("button");
            tile.type = "button";

            tile.addEventListener("click", function() {
                openSetCards(set);
            });

            // Show the set logo when the catalog provides one.
            if (set.logo) {
                const logo = document.createElement("img");
                logo.src = `${set.logo}.webp`;
                logo.alt = "";
                logo.addEventListener("error", function() {
                    logo.remove();
                });
                tile.appendChild(logo);
            }

            const title = document.createElement("strong");
            title.textContent = set.name;
            tile.appendChild(title);

            const count = document.createElement("span");
            count.textContent = `${set.cardCount.total} cards in set`;
            tile.appendChild(count);

            newestSets.appendChild(tile);
        }
        filterSets();
    } catch (error) {
        newestSets.textContent = error.message;
    }
}

// Open the full set list and clear any previously opened binder or search.
document.getElementById("sets-button").addEventListener("click", function() {
    document.getElementById("my-cards-filter").hidden = true;
    document.getElementById("sets-filter").hidden = false;
    newBinderForm.hidden = true; // Hide the binder form when leaving My Binders.
    const searchInput = document.getElementById("catalog-search");
    searchInput.value = "";
    searchInput.dispatchEvent(new Event("input"));

    binderList.replaceChildren();
    document.getElementById("card-list").replaceChildren();

    document.getElementById("home-guide").hidden = false;
    document.getElementById("home-guide").querySelector("ol").hidden = true;
    document.getElementById("sets-heading").textContent = "Browse Sets";

    loadNewestSets(Infinity); // An unlimited slice displays all the sets returned by the server.
});

loadNewestSets();

// Display the cards in the selected set.
async function openSetCards(set) {
    const dialog = document.getElementById("set-cards-dialog");
    const title = document.getElementById("set-cards-title");
    const status = document.getElementById("set-cards-status");
    const list = document.getElementById("set-cards-list");

    title.textContent = set.name;
    list.replaceChildren();
    status.textContent = "Loading cards…";
    // Keep the set pop-up open when refreshing after a save.
    if (!dialog.open) {
        dialog.showModal();
    }

    try {
        const response = await fetch(`/api/catalog/set?id=${encodeURIComponent(set.id)}`);
        if (!response.ok) {
            throw new Error("Could not load the cards in this set.");
        }

        // Show the artwork, number, and name for each card in the set.
        const details = await response.json();

        for (const card of details.cards) {
            const item = document.createElement("li");

            item.dataset.cardId = card.id; // Keep the printing ID so we can match this tile to the owned IDs.

            // Load thumbnails as the user scrolls through the set.
            if (card.image) {
                const image = document.createElement("img");
                image.src = `${card.image}/low.webp`;
                image.alt = "";
                image.loading = "lazy";
                
                image.addEventListener("error", function() {
                    image.remove();
                });

                item.appendChild(image);
            }

            // Open Card Details by clicking the card name.
            const label = document.createElement("button");
            label.type = "button";
            label.className = "set-card-details-link";
            label.textContent = `#${card.localId} ${card.name}`;
            label.addEventListener("click", function() {
                openCatalogCard(card, function() {
                    if (dialog.open) {
                        openSetCards(set);
                    }
                }, item.querySelector(".set-card-owned") !== null);
            });
            item.appendChild(label);
            item.querySelector("img")?.addEventListener("click", function() {
                label.click();
            });

            list.appendChild(item);
        }

        // Read the latest ownership data and match it to this set's card IDs.
        const ownedResponse = await fetch("/api/collection/owned-ids", { cache: "no-store" });

        if (!ownedResponse.ok) {
            status.textContent = `${details.cards.length} cards · Could not load collection progress`;
            return;
        }

        const ownedIds = new Set(await ownedResponse.json());

        function showSetProgress() {
            const count = details.cards.filter(card => ownedIds.has(card.id)).length;
            status.textContent = `${count} of ${details.cards.length} collected`;
        }

        // Use the same ownership button as the card search grid.
        const cardsById = new Map(details.cards.map(card => [card.id, card]));
        for (const item of list.children) {
            const card = cardsById.get(item.dataset.cardId);
            addCardOwnershipControl(item, card, ownedIds, function() {
                return {
                    setName: details.name ?? set.name,
                    cardNumber: card.localId ?? "",
                    rarity: ""
                };
            }, showSetProgress, function(message) {
                status.textContent = message;
            });
        }
        showSetProgress();
    } catch (error) {
        status.textContent = error.message;
    }
}

// Open Card Details from a search result or the set grid.
async function openCatalogCard(card, onSaved, linkOnly = false) {
    // Find the fields in the existing Card Details pop-up.
    const dialog = document.getElementById("card-details-dialog");
    const detailsName = document.getElementById("card-details-name");
    const detailsSet = document.getElementById("card-details-set");
    const detailsRarity = document.getElementById("card-details-rarity");
    const detailsCondition = document.getElementById("card-details-condition");
    const detailsStatus = document.getElementById("card-details-status");

    // Clear the previous card's details before opening the pop-up.
    detailsName.textContent = card.name;
    detailsSet.textContent = "";
    detailsRarity.textContent = "";
    detailsCondition.replaceChildren();
    detailsStatus.textContent = "Loading card details…";

    dialog.showModal();

    try {
        // Ask TCGdex for the details of the selected printing.
        const response = await fetch(`/api/catalog/card?id=${encodeURIComponent(card.id)}`);

        if (!response.ok) {
            throw new Error("Could not load the card details.");
        }

        const details = await response.json();
        detailsSet.textContent = details.set?.name ?? "Unknown";
        // Ask our C++ server for the binders saved in MySQL.
        const binderResponse = await fetch("/api/binders");

        if (!binderResponse.ok) {
            throw new Error("Could not load your binders.");
        }

        const binders = await binderResponse.json();
        const binderControls = document.getElementById("catalog-binder-controls");
        const binderPicker = document.getElementById("catalog-binder-picker");
        const saveButton = document.getElementById("catalog-save-button");
        // An owned card can be linked to a binder without changing its condition.
        const conditionPicker = document.getElementById("catalog-card-condition");
        conditionPicker.disabled = linkOnly;

        // Replace the click handler each time a new printing is previewed.
        saveButton.onclick = async function() {
            if (!binderPicker.value) {
                detailsStatus.textContent = "Choose a binder first.";
                return;
            }

            // Send the binder ID and card details using the names C++ expects.
            const formData = new URLSearchParams({
                binderId: binderPicker.value,
                tcgdexId: card.id,
                name: details.name ?? card.name,
                setName: details.set?.name ?? "",
                cardNumber: details.localId ?? "",
                rarity: details.rarity ?? "",
                imageUrl: card.image ? `${card.image}/low.webp` : "",
                condition: linkOnly ? "Keep existing" : conditionPicker.value
            });

            // Prevent a second click while the save is in progress.
            saveButton.disabled = true;
            detailsStatus.textContent = "Saving card…";

            try {
                const saveResponse = await fetch("/api/binders/import-card", {
                    method: "POST",
                    body: formData
                });
                const message = await saveResponse.text();

                if (!saveResponse.ok) {
                    throw new Error(message);
                }

                detailsStatus.textContent = message;
                onSaved?.(); // Refresh the set grid after MySQL confirms the save.
            } catch (error) {
                detailsStatus.textContent = error.message;
            } finally {
                saveButton.disabled = false;
            }
        };

        // Remove options from the last preview and list the saved binders.
        binderPicker.replaceChildren(new Option("Choose a binder", ""));

        for (const binder of binders) {
            binderPicker.add(new Option(binder.name, binder.binderId));
        }

        // Show the picker for this preview and hide it when the pop-up closes.
        if (dialog.open) {
            binderControls.hidden = false;
            dialog.addEventListener("close", function() {
                binderControls.hidden = true;
            }, { once: true });
        }

        detailsRarity.textContent = details.rarity ?? "Unknown";
        detailsStatus.textContent = "";

    } catch (error) {
        detailsStatus.textContent = error.message;
    }
}

// Save the binder name and refresh the binder covers.
newBinderForm.addEventListener("submit", async function(event) {
    event.preventDefault();

    const nameInput = document.getElementById("new-binder-name");
    const status = document.getElementById("new-binder-status");
    const createButton = newBinderForm.querySelector("button");
    const name = nameInput.value.trim();

    if (!name) {
        status.textContent = "Enter a binder name.";
        nameInput.focus();
        return;
    }

    createButton.disabled = true;
    status.textContent = "Creating binder…";

    try {
        const response = await fetch("/api/binders", {
            method: "POST",
            body: new URLSearchParams({ name })
        });
        const message = await response.text();

        if (!response.ok) {
            throw new Error(message || "Could not create the binder.");
        }

        newBinderForm.reset();
        status.textContent = "Binder created.";
        if (!newBinderForm.hidden) {
            await loadBinders();
        }
    } catch (error) {
        status.textContent = error.message;
    } finally {
        createButton.disabled = false;
    }
});

// Mark a printing owned or unowned without changing its binder links.
function addCardOwnershipControl(tile, card, ownedIds, getMetadata, onChange, onError) {
    const badge = document.createElement("span");
    const corner = document.createElement("button");
    corner.type = "button";
    corner.className = "set-card-check";
    corner.setAttribute("aria-label", `Owned: ${card.name}`);

    function showOwnership(owned) {
        corner.textContent = owned ? "✓" : "□";
        corner.setAttribute("aria-pressed", String(owned));
        badge.className = owned ? "set-card-owned" : "set-card-missing";
        badge.textContent = owned ? "Owned" : "Missing";
    }

    showOwnership(ownedIds.has(card.id));
    corner.addEventListener("click", async function() {
        const wasOwned = ownedIds.has(card.id);
        corner.disabled = true;

        try {
            let response;
            if (wasOwned) {
                const params = new URLSearchParams({ tcgdexId: card.id });
                response = await fetch(`/api/collection/mark-unowned?${params}`, { method: "PUT" });
            } else {
                const metadata = await getMetadata();
                response = await fetch("/api/binders/import-card", {
                    method: "POST",
                    body: new URLSearchParams({
                        binderId: "0",
                        tcgdexId: card.id,
                        name: card.name,
                        ...metadata,
                        imageUrl: card.image ? `${card.image}/low.webp` : "",
                        condition: "Unknown"
                    })
                });
            }

            if (!response.ok) {
                throw new Error(await response.text() || "Could not update ownership.");
            }

            if (wasOwned) {
                ownedIds.delete(card.id);
            } else {
                ownedIds.add(card.id);
            }
            showOwnership(!wasOwned);
            onChange();
        } catch (error) {
            onError(error.message);
        } finally {
            corner.disabled = false;
        }
    });

    tile.append(badge, corner);
}

// Filter the visible tiles as the user types.
const setsFilterInput = document.getElementById("sets-filter-input");
const myCardsFilterInput = document.getElementById("my-cards-filter-input");

function filterSets() {
    const query = setsFilterInput.value.trim().toLowerCase();
    for (const tile of document.querySelectorAll("#newest-sets > button")) {
        const name = tile.querySelector("strong").textContent.toLowerCase();
        tile.hidden = !name.includes(query);
    }
}

function filterMyCards() {
    const query = myCardsFilterInput.value.trim().toLowerCase();
    for (const tile of document.querySelectorAll("#card-list > .card-slot")) {
        tile.hidden = !tile.dataset.pokemon.includes(query);
    }
}

setsFilterInput.addEventListener("input", filterSets);
myCardsFilterInput.addEventListener("input", filterMyCards);

