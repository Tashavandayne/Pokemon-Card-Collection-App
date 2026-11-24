console.log("JavaScript is connected"); // tester

const myBindersButton = document.getElementById("my-binders-button");
const binderList = document.getElementById("binder-list");

// Let the navigation button load the list without changing the open binder.
myBindersButton.addEventListener("click", function() {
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

                    const addForm = document.getElementById("add-to-binder-form");
                    const picker = document.getElementById("binder-card-picker");
                    const addButton = addForm.querySelector("button");
                    const status = document.getElementById("binder-add-status");

                    // Fetch the catalog and list the cards missing from this binder.
                    addForm.hidden = false;
                    picker.replaceChildren();
                    addButton.disabled = true;
                    status.textContent = "Loading available cards…";

                    const catalogResponse = await fetch("/api/cards");
                    if (!catalogResponse.ok) {
                        status.textContent = "Could not load available cards.";
                        return;
                    }

                    const catalogCards = await catalogResponse.json();
                    const binderCardIds = new Set(binderCards.map(card => card.cardId));

                    for (const card of catalogCards) {
                        if (!binderCardIds.has(card.cardId)) {
                            const option = document.createElement("option");
                            option.value = card.cardId;
                            option.textContent = card.pokemon;
                            picker.appendChild(option);
                        }
                    }

                    addButton.disabled = picker.options.length === 0;
                    status.textContent = addButton.disabled ? "All catalog cards are already in this binder." : "";

                    // Save the selected card's link to this binder.
                    addForm.onsubmit = async function(event) {
                        event.preventDefault();
                        if (!picker.value || addButton.disabled) {
                            return;
                        }

                        const cardId = picker.value;
                        addButton.disabled = true;
                        status.textContent = "Adding card…";

                        try {
                            const addResponse = await fetch( `/api/binders/${binder.binderId}/cards/${cardId}`, { method: "PUT" }
                            );

                            if (!addResponse.ok) {
                                throw new Error(`Could not add the card (HTTP ${addResponse.status}).`);
                            }

                            // Reload the binder grid and picker from the server.
                            binderButton.click();
                        } catch (error) {
                            status.textContent = error.message;
                            addButton.disabled = false;
                        }
                    };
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

const addCardForm = document.getElementById("add-card-form");

// Add an event listener to the form submission to handle adding a new card.
addCardForm.addEventListener("submit", function(event) {
    event.preventDefault(); // Keep the form submission from reloading the page.
    const pokemonNameInput = document.getElementById("pokemon-name"); // Get the input field for the Pokémon name.
    const pokemonName = pokemonNameInput.value.trim(); // Get the value entered by the user and delete any leading/trailing whitespace.
    
    if (pokemonName === "") {
        alert("Please enter a Pokémon name."); // Alert the user if they didn't enter a name.
        return; // Stop the function from continuing if no name was entered.
    }

    // Send the entered Pokémon name to the server using a POST request.
    fetch("/api/cards", {
        method: "POST", // Use the POST method to send data to the server.
        body: pokemonName // Send the Pokémon name as the body of the request.
    }).then(function(response) {
        if (!response.ok) {
            throw new Error("The card could not be added."); // Throw an error if the server response is not OK.    
        }

        window.location.reload(); // Reload the page to show the updated card list after adding a new card.
    }).catch(function(error) {
        alert(error.message); // Alert the user if there was an error adding the card.
    });

    console.log("pokemonName", pokemonName); // Display the entered Pokémon name in the console.

});

// Request the card inventory from our C++ server.
fetch("/api/cards").then(function(response) {
    console.log("The response arrived!"); // tester
    return response.json(); // Parse the response as JSON.
}).then(function(cards) {
    console.log(cards); // Display the parsed card array in the console.

    const cardList = document.getElementById("card-list"); // Get the HTML element where we want to display the card elements.

    const cardSearch = document.getElementById("card-search"); // Get the search input element.

    cardSearch.addEventListener("input", function() {
        const searchText = cardSearch.value.toLowerCase(); // Get the search text and convert it to lowercase for case-insensitive matching.
        const cardSlots = cardList.querySelectorAll(".card-slot"); // Get all the card slot elements.

        for (let j = 0; j < cardSlots.length; j++) {
            const matches = cardSlots[j].dataset.pokemon.includes(searchText); // Check if the card's name includes the search text.

            if (matches) {
                cardSlots[j].style.display = "block"; // Show the card slot if it matches the search text.
            } else {
                cardSlots[j].style.display = "none"; // Hide the card slot if it doesn't match the search text.
            }
        }
    });

    // Show the full inventory when Home loads.
    renderCards(cards);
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

        cardImage.src = "images/" + cards[i].pokemon + ".png"; // Set the image file to display.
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

    // Apply the current search text to the newly displayed cards.
    document.getElementById("card-search").dispatchEvent(new Event("input"));
}