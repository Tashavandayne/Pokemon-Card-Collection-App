-- Demo 2 database setup. Run once on a fresh MySQL instance.
CREATE DATABASE capstone CHARACTER SET utf8mb4;
USE capstone;

-- Store named binders.
CREATE TABLE binders (
    binder_id INT AUTO_INCREMENT PRIMARY KEY,
    binder_name VARCHAR(100) NOT NULL
) ENGINE=InnoDB;

-- Store the card catalog.
CREATE TABLE cards (
    card_id INT AUTO_INCREMENT PRIMARY KEY,
    pokemon_name VARCHAR(100) NOT NULL,
    set_name VARCHAR(100),
    card_number VARCHAR(100),
    version VARCHAR(50),
    rarity VARCHAR(50),

    -- Store the printing ID and artwork URL for cards imported from TCGdex.
    tcgdex_id VARCHAR(100) NULL,
    image_url VARCHAR(512) NULL,
    CONSTRAINT uq_cards_tcgdex_id UNIQUE (tcgdex_id)
) ENGINE=InnoDB;

-- Store owned quantities by card and condition.
CREATE TABLE collection (
    collection_id INT AUTO_INCREMENT PRIMARY KEY,
    card_id INT NOT NULL,
    card_condition VARCHAR(50) NOT NULL,
    quantity INT NOT NULL DEFAULT 0,
    CONSTRAINT uq_collection_card_condition
        UNIQUE (card_id, card_condition),
    FOREIGN KEY (card_id) REFERENCES cards (card_id)
) ENGINE=InnoDB;

-- Track which cards appear in each binder.
CREATE TABLE binder_cards (
    binder_id INT NOT NULL,
    card_id INT NOT NULL,
    PRIMARY KEY (binder_id, card_id),
    FOREIGN KEY (binder_id) REFERENCES binders (binder_id),
    FOREIGN KEY (card_id) REFERENCES cards (card_id)
) ENGINE=InnoDB;

-- Store named decks.
CREATE TABLE decks (
    deck_id INT AUTO_INCREMENT PRIMARY KEY,
    deck_name VARCHAR(100) NOT NULL
) ENGINE=InnoDB;

-- Track the cards and quantities in each deck.
CREATE TABLE deck_cards (
    deck_id INT NOT NULL,
    card_id INT NOT NULL,
    quantity INT NOT NULL DEFAULT 1,
    PRIMARY KEY (deck_id, card_id),
    FOREIGN KEY (deck_id) REFERENCES decks (deck_id),
    FOREIGN KEY (card_id) REFERENCES cards (card_id)
) ENGINE=InnoDB;

-- Track cards on the wishlist.
CREATE TABLE wishlist (
    card_id INT PRIMARY KEY,
    FOREIGN KEY (card_id) REFERENCES cards (card_id)
) ENGINE=InnoDB;

-- Create the starter binder.
INSERT INTO binders (binder_name)
VALUES ('My Pokemon Binder');

SET @starter_binder_id = LAST_INSERT_ID();

-- Add the five card printings shown in the starter binder.
INSERT INTO cards (pokemon_name, set_name, card_number, rarity)
VALUES
    ('Pikachu', 'Ascended Heroes', '276/217', 'Special Illustration Rare'),
    ('Charizard', 'Phantasmal Flames', '125/094', 'Special Illustration Rare'),
    ('Bulbasaur', 'MEP Black Star Promos', '037', 'Black Star Promo'),
    ('Slowbro', 'Pitch Black', '090/084', 'Illustration Rare'),
    ('Jigglypuff', 'Hidden Fates', '41/68', 'Common');

-- Put all five starter cards in the binder.
INSERT INTO binder_cards (binder_id, card_id)
SELECT @starter_binder_id, card_id
FROM cards;

-- Seed the owned quantities shown in the Demo 2 binder.
INSERT INTO collection (card_id, card_condition, quantity)
SELECT card_id, 'Unknown',
       CASE pokemon_name
           WHEN 'Pikachu' THEN 80
           WHEN 'Charizard' THEN 76
           WHEN 'Jigglypuff' THEN 1
       END
FROM cards
WHERE pokemon_name IN ('Pikachu', 'Charizard', 'Jigglypuff');

