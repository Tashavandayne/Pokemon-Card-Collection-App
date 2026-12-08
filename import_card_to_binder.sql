USE capstone;

-- Replace the existing procedure with the version below.
DROP PROCEDURE IF EXISTS import_card_to_binder;

DELIMITER $$

CREATE PROCEDURE import_card_to_binder(
    IN p_binder_id INT,
    IN p_tcgdex_id VARCHAR(100),
    IN p_card_name VARCHAR(100),
    IN p_set_name VARCHAR(100),
    IN p_card_number VARCHAR(100),
    IN p_rarity VARCHAR(50),
    IN p_image_url VARCHAR(512),
    IN p_condition VARCHAR(50)
)
BEGIN
    DECLARE saved_card_id INT;

    -- Undo both changes if either insert fails.
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;

    START TRANSACTION;

    -- Save the printing, or reuse its existing card ID on a repeat import.
    INSERT INTO cards (
        tcgdex_id, pokemon_name, set_name, card_number, rarity, image_url
    )
    VALUES (
        p_tcgdex_id, p_card_name, p_set_name, p_card_number, p_rarity, p_image_url
    )
    ON DUPLICATE KEY UPDATE card_id = LAST_INSERT_ID(card_id);

    SET saved_card_id = LAST_INSERT_ID();

    -- Create a binder link only when the user chose a binder.
    IF p_binder_id > 0 THEN
        INSERT INTO binder_cards (binder_id, card_id)
        VALUES (p_binder_id, saved_card_id)
        ON DUPLICATE KEY UPDATE card_id = saved_card_id;
    END IF;

    -- Record an owned copy unless the user is only adding a binder link.
    IF p_condition <> 'Keep existing' THEN
        INSERT INTO collection (card_id, card_condition, quantity)
        VALUES (saved_card_id, p_condition, 1)
        ON DUPLICATE KEY UPDATE quantity = GREATEST(collection.quantity, 1);
    END IF;
    
    COMMIT;
END$$

DELIMITER ;

-- Confirm MySQL has the procedure available for C++ to call.
SHOW PROCEDURE STATUS
WHERE Db = 'capstone' AND Name = 'import_card_to_binder';




-- Check the actual cards table the app is using.
SHOW COLUMNS FROM capstone.cards;





