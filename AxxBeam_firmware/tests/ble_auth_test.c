/* PC test for Core/Src/ble_auth.c. From AxxBeam_firmware:
 *   gcc -Wall -Wextra -ICore/Inc tests/ble_auth_test.c Core/Src/ble_auth.c -o build/ble_auth_test
 */
#include "ble_auth.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do{ if (!(x)){ printf("FAILED line %d: %s\n", __LINE__, #x); exit(1); } }while(0)

static const uint8_t NONCE[8] = {0xef, 0xcd, 0xab, 0x89, 0x67, 0x45, 0x23, 0x01};
#define NONCE_HEX "0123456789abcdef"

static char line[256];
static const char *command;

static const char *sign(const uint8_t *key, const char *nonce, int slot, uint32_t counter, const char *cmd){
	char text[200];
	sprintf(text, "%s,%d,%08x,%s", nonce, slot, (unsigned)counter, cmd);
	unsigned long long tag = auth_siphash(key, text, strlen(text));
	sprintf(line, "__S__:%d,%08x,%08x%08x,%s", slot, (unsigned)counter,
		(unsigned)(tag >> 32), (unsigned)tag, cmd);
	return line;
}

int main(void){
	uint8_t k0[16], k1[16], seq[15];
	for (int i = 0; i < 16; i++){
		k0[i] = (uint8_t)i;
		k1[i] = (uint8_t)(0xF0 + i);
		if (i < 15) seq[i] = (uint8_t)i;
	}

	// Reference vector from the SipHash paper
	CHECK(auth_siphash(k0, seq, 15) == 0xa129ca6149be45e5ULL);

	// Vector shared with the app (LampAuthTest.java)
	CHECK(strcmp(sign(k0, NONCE_HEX, 2, 0x1a, "__SET__:2,1,1,1,1,1"),
		"__S__:2,0000001a,dbde04ae901927b8,__SET__:2,1,1,1,1,1") == 0 || (puts(line), 0));

	// Nothing paired, no nonce
	auth_clear();
	CHECK(auth_check_line("__LONGPRESS__", &command) == AUTH_UNSIGNED);
	CHECK(auth_slot_for(0x11) == 0);
	auth_set_key(0, 0x11, k0);
	CHECK(auth_check_line(sign(k0, NONCE_HEX, 0, 1, "__LONGPRESS__"), &command) == AUTH_BAD);
	CHECK(auth_check_line(sign(k0, "", 0, 1, "__LONGPRESS__"), &command) == AUTH_BAD);
	char reply[AUTH_REPLY_MAX];
	auth_reply_status(reply, 0x11, 2);
	CHECK(strcmp(reply, "AUTH:ERR") == 0);
	auth_set_nonce(NONCE);

	// Good commands, with module status text in front
	CHECK(auth_check_line(sign(k0, NONCE_HEX, 0, 1, "__LONGPRESS__"), &command) == AUTH_OK);
	CHECK(strcmp(command, "__LONGPRESS__") == 0);
	char junk[400];
	sprintf(junk, "%%STREAM_OPEN%%__S__:0,000%s", sign(k0, NONCE_HEX, 0, 2, "__SHORTPRESS__"));
	CHECK(auth_check_line(junk, &command) == AUTH_OK);

	// Replay, older counter, wrong key, other slot, unused slot, other start
	CHECK(auth_check_line(junk, &command) == AUTH_BAD);
	CHECK(auth_check_line(sign(k0, NONCE_HEX, 0, 1, "__LONGPRESS__"), &command) == AUTH_BAD);
	CHECK(auth_check_line(sign(k1, NONCE_HEX, 0, 9, "__LONGPRESS__"), &command) == AUTH_BAD);
	CHECK(auth_check_line(sign(k0, NONCE_HEX, 1, 9, "__LONGPRESS__"), &command) == AUTH_BAD);
	uint8_t zero[16] = {0};
	CHECK(auth_check_line(sign(zero, NONCE_HEX, 3, 9, "__LONGPRESS__"), &command) == AUTH_BAD);
	CHECK(auth_check_line(sign(k0, "0123456789abcdee", 0, 9, "__LONGPRESS__"), &command) == AUTH_BAD);

	// Every single-character change and every truncation of a good line
	char good[256];
	int tested = 0;
	strcpy(good, sign(k0, NONCE_HEX, 0, 9, "__SET__:2,1,1,1,1,1"));
	for (size_t i = 0; i < strlen(good); i++){
		for (int c = 0x20; c < 0x7F; c++){
			char bad[256];
			strcpy(bad, good);
			if (bad[i] == c) continue;
			bad[i] = (char)c;
			CHECK(auth_check_line(bad, &command) != AUTH_OK);
			tested++;
		}
		char cut[256];
		strcpy(cut, good);
		cut[i] = '\0';
		CHECK(auth_check_line(cut, &command) != AUTH_OK);
	}
	strcat(good, " ");
	CHECK(auth_check_line(good, &command) == AUTH_BAD);
	good[strlen(good) - 1] = '\0';
	CHECK(auth_check_line(good, &command) == AUTH_OK); // failures did not use up the counter

	// Pairing another phone and reloading must not make old commands valid again
	CHECK(auth_slot_for(0x22) == 1);
	auth_set_key(1, 0x22, k1);
	AuthTable flash = *auth_table();
	auth_load(&flash);
	CHECK(auth_check_line(good, &command) == AUTH_BAD);
	CHECK(auth_check_line(sign(k1, NONCE_HEX, 1, 1, "__LONGPRESS__"), &command) == AUTH_OK);
	auth_reply_status(reply, 0x11, 2);
	CHECK(strcmp(reply, "AUTH:0," NONCE_HEX ",00000009,2") == 0);
	auth_reply_status(reply, 0x99, 1);
	CHECK(strcmp(reply, "AUTH:-," NONCE_HEX ",00000000,1") == 0);

	// Same phone again: same slot. The fifth phone replaces the oldest.
	CHECK(auth_slot_for(0x11) == 0);
	auth_set_key(2, 0x33, k1);
	auth_set_key(3, 0x44, k1);
	CHECK(auth_slot_for(0x55) == 0 && auth_slot_for(0x33) == 2);
	flash = *auth_table();
	auth_set_key(0, 0x55, k1);
	CHECK(auth_find(0x11) == -1 && auth_find(0x55) == 0 && auth_slot_for(0x66) == 1);
	CHECK(auth_check_line(sign(k0, NONCE_HEX, 0, 50, "__LONGPRESS__"), &command) == AUTH_BAD);
	auth_set_key(2, 0x33, k0); // pairing a known phone again does not change the order
	CHECK(auth_slot_for(0x66) == 1);
	auth_load(&flash);

	// Power lost while the table is written: words are written in order, the rest
	// stays erased. Never a usable key, except with the complete table.
	flash = *auth_table();
	for (size_t words = 0; words <= AUTH_TABLE_WORDS; words++){
		AuthTable torn;
		memset(&torn, 0xFF, sizeof(torn));
		memcpy(&torn, &flash, words*4);
		auth_load(&torn);
		CHECK((auth_find(0x11) == 0) == (words == AUTH_TABLE_WORDS));
		CHECK((auth_check_line(sign(k0, NONCE_HEX, 0, 100, "__LONGPRESS__"), &command) == AUTH_OK)
			== (words == AUTH_TABLE_WORDS));
	}

	// Factory reset
	auth_clear();
	CHECK(auth_find(0x11) == -1);
	CHECK(auth_check_line(sign(k0, NONCE_HEX, 0, 101, "__LONGPRESS__"), &command) == AUTH_BAD);

	CHECK(auth_parse_id("0000001a") == 0x1a);
	CHECK(auth_parse_id("0000001") == 0 && auth_parse_id("0000001a0") == 0 && auth_parse_id("0000001A") == 0);

	// Pairing reply; also shared with the app
	auth_set_key(0, 0x11, k0);
	auth_reply_paired(reply, 0);
	CHECK(strlen(reply) < AUTH_REPLY_MAX);
	CHECK(strcmp(reply, "PAIRED:0,000102030405060708090a0b0c0d0e0f,9c89f4eb442ead7c") == 0 || (puts(reply), 0));

	printf("ble_auth: %d altered commands rejected, ALL PASS\n", tested);
	return 0;
}
