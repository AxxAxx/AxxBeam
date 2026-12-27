/* Phone pairing and command signatures, see ble_auth.h for the protocol. */
#include "ble_auth.h"
#include <string.h>

#define AUTH_TABLE_MAGIC 0xA07B0001U

static AuthTable table;
static uint32_t last_counter[AUTH_SLOTS];
static char nonce_hex[17];   // empty = no nonce, nothing is accepted

/* ------------------------- SipHash-2-4 ------------------------- */

#define ROTL(x, b) (((x) << (b)) | ((x) >> (64 - (b))))

static void sip_round(uint64_t v[4]){
	v[0] += v[1]; v[1] = ROTL(v[1], 13); v[1] ^= v[0]; v[0] = ROTL(v[0], 32);
	v[2] += v[3]; v[3] = ROTL(v[3], 16); v[3] ^= v[2];
	v[0] += v[3]; v[3] = ROTL(v[3], 21); v[3] ^= v[0];
	v[2] += v[1]; v[1] = ROTL(v[1], 17); v[1] ^= v[2]; v[2] = ROTL(v[2], 32);
}

static void sip_block(uint64_t v[4], uint64_t m){
	v[3] ^= m;
	sip_round(v);
	sip_round(v);
	v[0] ^= m;
}

static uint64_t load_le64(const uint8_t *p){
	uint64_t x = 0;
	for (int i = 7; i >= 0; i--){
		x = (x << 8) | p[i];
	}
	return x;
}

uint64_t auth_siphash(const uint8_t key[AUTH_KEY_BYTES], const void *data, size_t len){
	const uint8_t *p = data;
	uint64_t k0 = load_le64(key);
	uint64_t k1 = load_le64(key + 8);
	uint64_t v[4] = {
		k0 ^ 0x736f6d6570736575ULL, k1 ^ 0x646f72616e646f6dULL,
		k0 ^ 0x6c7967656e657261ULL, k1 ^ 0x7465646279746573ULL};
	uint64_t last = (uint64_t)(len & 0xFF) << 56;

	for (; len >= 8; len -= 8, p += 8){
		sip_block(v, load_le64(p));
	}
	for (size_t i = 0; i < len; i++){
		last |= (uint64_t)p[i] << (8*i);
	}
	sip_block(v, last);
	v[2] ^= 0xFF;
	for (int i = 0; i < 4; i++){
		sip_round(v);
	}
	return v[0] ^ v[1] ^ v[2] ^ v[3];
}

/* ---------------------------- Hex ------------------------------ */

/* The C library's reduced printf has no 64-bit support */
static char *put_hex(char *out, uint64_t value, int digits){
	for (int i = digits - 1; i >= 0; i--){
		out[i] = "0123456789abcdef"[value & 0xF];
		value >>= 4;
	}
	out[digits] = '\0';
	return out + digits;
}

/* Exactly `digits` lowercase hex digits. Returns 0 on anything else. */
static int get_hex(const char *s, int digits, uint64_t *value){
	*value = 0;
	for (int i = 0; i < digits; i++){
		char c = s[i];
		if (c >= '0' && c <= '9'){
			*value = (*value << 4) | (uint64_t)(c - '0');
		}
		else if (c >= 'a' && c <= 'f'){
			*value = (*value << 4) | (uint64_t)(c - 'a' + 10);
		}
		else{
			return 0; // also stops at the end of the string
		}
	}
	return 1;
}

uint32_t auth_parse_id(const char *s){
	uint64_t id;
	if (!get_hex(s, 8, &id) || s[8] != '\0'){
		return 0;
	}
	return (uint32_t)id;
}

/* ------------------------- Key table --------------------------- */

/* Detects damage only (torn or worn flash); the key is no secret. */
static uint32_t table_check(const AuthTable *t){
	static const uint8_t check_key[AUTH_KEY_BYTES] = "AxxBeam keytable";
	return (uint32_t)auth_siphash(check_key, t, offsetof(AuthTable, check));
}

/* last_counter is left alone: the table is also reloaded after pairing one phone,
 * and commands the others have sent must stay used up. */
void auth_clear(void){
	memset(&table, 0, sizeof(table));
	table.magic = AUTH_TABLE_MAGIC;
	table.check = table_check(&table);
}

void auth_load(const AuthTable *stored){
	auth_clear();
	if (stored->magic == AUTH_TABLE_MAGIC && stored->check == table_check(stored)){
		table = *stored;
	}
}

const AuthTable *auth_table(void){
	return &table;
}

int auth_find(uint32_t id){
	for (int i = 0; id != 0 && i < AUTH_SLOTS; i++){
		if (table.slot[i].id == id){
			return i;
		}
	}
	return -1;
}

int auth_slot_for(uint32_t id){
	int slot = auth_find(id); // pairing the same phone again replaces its key
	for (int i = 0; slot < 0 && i < AUTH_SLOTS; i++){
		if (table.slot[i].id == 0){
			slot = i;
		}
	}
	return (slot < 0) ? (int)(table.next % AUTH_SLOTS) : slot;
}

void auth_set_key(int slot, uint32_t id, const uint8_t key[AUTH_KEY_BYTES]){
	if (table.slot[slot].id != id){
		table.next = (uint32_t)(slot + 1) % AUTH_SLOTS;
	}
	table.slot[slot].id = id;
	memcpy(table.slot[slot].key, key, AUTH_KEY_BYTES);
	table.check = table_check(&table);
	last_counter[slot] = 0;
}

/* ------------------------ Signatures --------------------------- */

void auth_set_nonce(const uint8_t random[8]){
	put_hex(nonce_hex, load_le64(random), 16);
}

int auth_has_nonce(void){
	return nonce_hex[0] != '\0';
}

AuthResult auth_check_line(const char *line, const char **command){
	/* Last occurrence: the remains of a cut-off command may stand in front.
	 * No command contains the prefix, so a complete one is always the last. */
	const char *s = NULL;
	for (const char *p = line; (p = strstr(p, AUTH_SIGN_PREFIX)) != NULL; p++){
		s = p;
	}
	if (s == NULL){
		return AUTH_UNSIGNED;
	}
	s += strlen(AUTH_SIGN_PREFIX);

	// <slot>,<counter 8>,<tag 16>,<command>
	uint64_t counter, tag;
	if (s[0] < '0' || s[0] >= '0' + AUTH_SLOTS || s[1] != ','
			|| !get_hex(s + 2, 8, &counter) || s[10] != ','
			|| !get_hex(s + 11, 16, &tag) || s[27] != ',' || s[28] == '\0'){
		return AUTH_BAD;
	}
	int slot = s[0] - '0';
	const char *cmd = s + 28;
	size_t cmd_len = strlen(cmd);

	char text[128];
	if (!auth_has_nonce() || table.slot[slot].id == 0 || 28 + cmd_len > sizeof(text)){
		return AUTH_BAD;
	}
	memcpy(text, nonce_hex, 16);
	text[16] = ',';
	memcpy(text + 17, s, 11);          // "<slot>,<counter>,"
	memcpy(text + 28, cmd, cmd_len);

	// One 64-bit compare: its duration does not tell how many digits are right
	if (auth_siphash(table.slot[slot].key, text, 28 + cmd_len) != tag
			|| counter <= last_counter[slot]){
		return AUTH_BAD;
	}
	last_counter[slot] = (uint32_t)counter;
	*command = cmd;
	return AUTH_OK;
}

/* -------------------------- Replies ---------------------------- */

/* "AUTH:<slot or ->,<nonce>,<last counter>,<bootloader>" */
void auth_reply_status(char *out, uint32_t id, int bootloader){
	int slot = auth_find(id);
	strcpy(out, "AUTH:");
	out += 5;
	if (!auth_has_nonce()){
		strcpy(out, "ERR");
		return;
	}
	*out++ = (slot < 0) ? '-' : (char)('0' + slot);
	*out++ = ',';
	memcpy(out, nonce_hex, 16);
	out += 16;
	*out++ = ',';
	out = put_hex(out, (slot < 0) ? 0 : last_counter[slot], 8);
	*out++ = ',';
	*out++ = (char)('0' + bootloader);
	*out = '\0';
}

/* "PAIRED:<slot>,<key>,<tag>". The tag is the signature of "PAIRED,<slot>": the
 * app uses it to detect a key that was damaged on the way. */
void auth_reply_paired(char *out, int slot){
	char text[] = "PAIRED,0";
	text[7] = (char)('0' + slot);
	strcpy(out, "PAIRED:");
	out += 7;
	*out++ = (char)('0' + slot);
	*out++ = ',';
	for (int i = 0; i < AUTH_KEY_BYTES; i++){
		out = put_hex(out, table.slot[slot].key[i], 2);
	}
	*out++ = ',';
	put_hex(out, auth_siphash(table.slot[slot].key, text, 8), 16);
}
