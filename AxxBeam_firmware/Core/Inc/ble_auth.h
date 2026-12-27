/*
 * Phone pairing and command signatures for the AxxBeam BLE link.
 *
 * The RN4871 cannot enforce pairing on its transparent UART, so commands that
 * control the lamp carry a signature made with a 128-bit key. The key is created
 * by the lamp and sent once, after a short press on the lamp's own button.
 *
 *   __S__:<slot>,<counter>,<tag>,<command>
 *     slot     0-3, the phone's place in the key table
 *     counter  8 lowercase hex digits, must increase with every command
 *     tag      16 lowercase hex digits: SipHash-2-4 with the phone's key over the
 *              text "<nonce>,<slot>,<counter>,<command>"
 *   nonce      16 lowercase hex digits, random, new on every start of the lamp
 *
 * The nonce makes signatures from earlier starts worthless, so the counters live
 * in RAM and no flash is written per command.
 *
 * This file has no hardware dependencies: it is also compiled on the PC by
 * tests/ble_auth_test.c. The app's mirror of it is LampAuth.java.
 */
#ifndef INC_BLE_AUTH_H_
#define INC_BLE_AUTH_H_

#include <stddef.h>
#include <stdint.h>

#define AUTH_SLOTS       4
#define AUTH_KEY_BYTES   16
#define AUTH_SIGN_PREFIX "__S__:"

/* One paired phone. id is a random number the app chose; 0 = slot not used. */
typedef struct {
	uint32_t id;
	uint8_t  key[AUTH_KEY_BYTES];
} AuthSlot;

/* Key table exactly as stored in flash */
typedef struct {
	uint32_t magic;
	AuthSlot slot[AUTH_SLOTS];
	uint32_t next;   // slot to reuse when all are taken: the oldest pairing
	uint32_t check;
} AuthTable;
#define AUTH_TABLE_WORDS (sizeof(AuthTable)/4)

typedef enum {
	AUTH_UNSIGNED,  // no signature in the line
	AUTH_BAD,       // wrong signature, unknown slot, replayed, or no nonce
	AUTH_OK
} AuthResult;

uint64_t auth_siphash(const uint8_t key[AUTH_KEY_BYTES], const void *data, size_t len);

/* Take over a table read from flash; anything damaged gives an empty table. */
void auth_load(const AuthTable *stored);
void auth_clear(void);
const AuthTable *auth_table(void);

/* Random number for this start of the lamp. Without it every signature fails. */
void auth_set_nonce(const uint8_t random[8]);
int auth_has_nonce(void);

/* Slot of a phone (-1 = not paired) / slot to pair it into. A full table gives up
 * its oldest phone: the user confirms with the button, and the factory reset is
 * out of reach on lamps whose old bootloader does not open the button menu. */
int auth_find(uint32_t id);
int auth_slot_for(uint32_t id);
void auth_set_key(int slot, uint32_t id, const uint8_t key[AUTH_KEY_BYTES]);

/* Check a received line. On AUTH_OK *command points at the signed command. */
AuthResult auth_check_line(const char *line, const char **command);

/* Parse exactly 8 hex digits followed by the end of the string; 0 = invalid */
uint32_t auth_parse_id(const char *s);

/* Reply texts. AUTH_REPLY_MAX is enough for each of them. */
#define AUTH_REPLY_MAX 64
void auth_reply_status(char *out, uint32_t id, int bootloader);
void auth_reply_paired(char *out, int slot);

#endif /* INC_BLE_AUTH_H_ */
