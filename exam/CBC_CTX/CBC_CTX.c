#define _CRT_SECURE_NO_WARNINGS

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "AES32.h"
#include "HexByte.h"

typedef unsigned char byte;

// 파일 내용을 출력하기
void print_array_contents(byte b[], int size) {
        
    long long offset = 0;
	int num_block = size / 16;
    for (int i = 0; i < num_block; i++) {
        printf("%08zx  ", offset);
        for (int j = 0; j < 16; j++) {
            printf("%02x ", b[offset + j]);
            if (j == 7) printf(" ");
        }
        printf(" |");
        for (int j = 0; j < 16; j++) {
            unsigned char c = b[offset + j];
            putchar((c >= 32 && c < 127) ? c : '.');
        }
        printf("|\n");
        offset += 16;
    }
    
	int n = size - num_block * 16;
    if (n != 0) {
        printf("%08zx  ", offset);
        for (int j = 0; j < 16; j++) {
            if (j < n) {
                printf("%02x ", b[offset + j]);
            }
            else {
                printf("   ");
            }
            if (j == 7) printf(" ");
        }
        // ASCII 표현
        printf(" |");
        for (int j = 0; j < n; j++) {
            unsigned char c = b[offset + j];
            putchar((c >= 32 && c < 127) ? c : '.');
        }
        printf("|\n");
    }
}

//===============================================
// 패딩된 한 블록에서 패딩을 제외한 바이트 수 구하기
// 입력: 패딩된 한 블록 (16바이트)
// 출력값: 0, 1, 2, ... , 15, (-1: 오류)
// 패딩: 80 00 00 00 ... 00
int pt_length(byte padded[16]) {
    int position80;
    position80 = 15;
    for (int i = 15; i > 0; i--) {
        if (padded[i] != 0x00) break;
        position80--;
    }
    if (padded[position80] != 0x80) {
        printf("Padding error: 0x80 not found.\n");
        // (1) 0x00이 끝나는 지점에서 0x80이 없을 때,
        // (2) 0x00이 계속 나올 때
        return -1; // (1) or (2)
    }
    else {
        return position80; // 패딩을 제외한 바이트 수
    }
}


// CBC-CTX 암호화 하기 
void AES_CBC_CTX_Enc(byte PT[], int size, byte key[16], byte IV[16], byte CT[]) {
	if (size <= 16) { // 2블록 이상에서만 CBC-CTX 암호화 가능
        printf("Plaintext size error (<=16)\n");
        return;
	}

    int num_normal_block, last_bytes; 
    last_bytes = (size % 16) == 0 ? 16 : size % 16; // 마지막 블록의 바이트 수 (0~15)
    num_normal_block = (size-last_bytes) / 16 - 1; // 마지막 블록과 마지막에서 두번째 블록을 제외한 블록 수
	
	byte pt[16], ct[16], prev_ct[16];
	u32 rk[11][4]; // 라운드 키
	AES32_Enc_KeySchedule(key, rk);

	copy_b_array(IV, 16, prev_ct); // 초기화 벡터 설정
    for(int i = 0; i < num_normal_block; i++) {
        copy_b_array(PT + i * 16, 16, pt); // 평문 블록 복사        
		xor_b_array(pt, 16, prev_ct); // 이전 암호문과 XOR
        AES32_Encrypt(pt, rk, ct); // AES 암호화
        copy_b_array(ct, 16, CT + i * 16); // 암호문 블록 복사
        copy_b_array(ct, 16, prev_ct); // 현재 암호문을 이전 암호문으로 저장
	}
    
    byte c1[16], c2[16];
    copy_b_array(PT + num_normal_block * 16, 16, pt); // 평문 블록 복사 
    xor_b_array(pt, 16, prev_ct);
    AES32_Encrypt(pt, rk, c1); // AES 암호화
    copy_b_array(c1, 16, prev_ct); // 현재 암호문을 이전 암호문으로 저장
    for(int i=0; i< 16; i++) {
        // 마지막 블록 평문
        pt[i] = (i < last_bytes) ? PT[(num_normal_block + 1) * 16 + i] : 0x00;
	}
    xor_b_array(pt, 16, prev_ct);
	AES32_Encrypt(pt, rk, c2); // AES 암호화
    for(int i=0; i<last_bytes; i++) {
        CT[num_normal_block * 16 + i] = c1[i]; 
	}
    for (int i = 0; i < 16; i++) {
        CT[num_normal_block * 16 + last_bytes + i] = c2[i];
    }
}

// CBC-CTX 복호화 하기 
void AES_CBC_CTX_Dec(byte CT[], int size, byte key[16], byte IV[16], byte PT[]) {
    if (size <= 16) { // 2블록 이상에서만 CBC-CTX 암호화 가능
        printf("Plaintext size error (<=16)\n");
        return;
    }

    int num_normal_block, last_bytes;
    last_bytes = (size % 16) == 0 ? 16 : size % 16; // 마지막 블록의 바이트 수 (0~15)
    num_normal_block = (size - last_bytes) / 16 - 1; // 마지막 블록과 마지막에서 두번째 블록을 제외한 블록 수

    byte pt[16], ct[16], prev_ct[16];
    u32 rk[11][4]; // 라운드 키
    AES32_Dec_KeySchedule(key, rk);

    copy_b_array(IV, 16, prev_ct); // 초기화 벡터 설정
    for (int i = 0; i < num_normal_block; i++) {
        copy_b_array(CT + i * 16, 16, ct); // 암호문 블록 복사        
        AES32_EqDecrypt(ct, rk, pt); // AES 복호화
        xor_b_array(pt, 16, prev_ct); // 이전 암호문과 XOR     
        copy_b_array(pt, 16, PT + i * 16); // 평문 블록 복사
        copy_b_array(ct, 16, prev_ct); // 현재 암호문을 이전 암호문으로 저장
    }

    byte c1[16], c2[16], p1[16], p2[16];
    copy_b_array(CT + size - 16, 16, ct); // 마지막 블록 암호문 복사 
    AES32_EqDecrypt(ct, rk, p2); // AES 복호화
    for (int i = 0; i < 16; i++) {
        c1[i] = (i < last_bytes) ? CT[num_normal_block * 16 + i] : p2[i];
    }
    AES32_EqDecrypt(c1, rk, p1); // AES 복호화
    xor_b_array(p1, 16, prev_ct);
	copy_b_array(p1, 16, PT + num_normal_block * 16); // 평문 블록 복사
    for (int i = 0; i < last_bytes; i++) {
        PT[num_normal_block * 16 + last_bytes + i] = p2[i]^c1[i];
    }
}


void CBC_CTX_test() {
    byte pt[56] = { 0, };
    byte ct[56] = { 0, };
    byte dec_pt[56] = { 0, };

    byte key[16];
    byte iv[16];

    int pt_bytes = 55;

    for (int i = 0; i < 16; i++) {
        key[i] = (byte)i+1; //i
        iv[i] = (byte)(15 - i);
    }

    printf("Plaintext:\n");
	print_array_contents(pt, pt_bytes);
    AES_CBC_CTX_Enc(pt, pt_bytes, key, iv, ct);
    printf("Ciphertext:\n");
    print_array_contents(ct, pt_bytes);
	AES_CBC_CTX_Dec(ct, pt_bytes, key, iv, dec_pt);
	printf("Decrypted Plaintext:\n");
	print_array_contents(dec_pt, pt_bytes);

	print_b_array(ct, pt_bytes, "Ciphertext");
}
int main() {
    CBC_CTX_test();
}