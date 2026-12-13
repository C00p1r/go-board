#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define KATAGO_PATH "katago.exe"
#define MODEL_PATH  "kata1-b18c384nbt-s9791399168-d4261348054.bin.gz"
#define CONFIG_PATH "gtp_custom.cfg" // gtp (Go Text Protocol)
#define MAX_THINK_SECONDS 3 // gtp_custom.cfg has no limit, so KataGo would keep thinking

#define COM_PORT "\\\\.\\COM5"
#define BAUD_RATE CBR_9600

#define BOARD_W 9 // x
#define BOARD_H 9 // y

#define EMPTY 0
#define BLACK 1
#define WHITE 2

HANDLE hChildStd_IN_Wr = NULL;
HANDLE hChildStd_OUT_Rd = NULL;
HANDLE hSerial = INVALID_HANDLE_VALUE;

const char XS[] = "ABCDEFGHJ"; // skip I
int board[BOARD_H][BOARD_W] = {0}; // board[y][x]
int cur_x = BOARD_W / 2, cur_y = BOARD_H / 2;
int turn = BLACK;

const int DY[4] = {-1, 1, 0, 0};
const int DX[4] = {0, 0, -1, 1}; // direction array: up, down, left, right

int gtp_to_coord(const char *gtp, int *x, int *y) { // E5 -> (x = 4, y = 4)
	char x_char = toupper(gtp[0]);
	const char *ptr = strchr(XS, x_char);
	if (!ptr /* ptr == NULL */ || strlen(gtp) < 2) return 0;
	
	*x = (int)(ptr - XS);
	int num = atoi(&gtp[1]);
	if (num < 1 || num > 9) return 0;
	
	*y = 9 - num;
	return 1;
}

// COM Port
int init_serial(const char *port_name) {
	hSerial = CreateFileA(port_name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
	if (hSerial == INVALID_HANDLE_VALUE) return 0;
	
	DCB dcbSerialParams = {0};
	dcbSerialParams.DCBlength = sizeof(dcbSerialParams);
	if (!GetCommState(hSerial, &dcbSerialParams)) return 0;
	
	dcbSerialParams.BaudRate = BAUD_RATE; // 9600 bps
	dcbSerialParams.ByteSize = 8;         // 8 bits
	dcbSerialParams.StopBits = ONESTOPBIT; // 1 stop bit
	dcbSerialParams.Parity   = NOPARITY;   // No parity
	if (!SetCommState(hSerial, &dcbSerialParams)) return 0;
	
	COMMTIMEOUTS timeouts = {0};
	timeouts.ReadIntervalTimeout = 50;
	timeouts.ReadTotalTimeoutConstant = 0;
	timeouts.ReadTotalTimeoutMultiplier = 0;
	SetCommTimeouts(hSerial, &timeouts);
	
	PurgeComm(hSerial, PURGE_RXCLEAR | PURGE_TXCLEAR);
	return 1;
}

// communication between main.c and pic18f4520
int serial_read_line(char *buf, int max_len) {
	int idx = 0;
	char ch;
	DWORD dwRead;
	while (idx < max_len - 1) {
		if (!ReadFile(hSerial, &ch, 1, &dwRead, NULL)) return 0;
		if (dwRead == 0) continue; // keep waiting chip
		
		if (ch == '\r' || ch == '\n') {
			if (idx == 0) continue;
			buf[idx] = '\0';
			return 1;
		}
		buf[idx++] = ch;
	}
	buf[idx] = '\0';
	return idx > 0;
}

void serial_write_text(const char *text) {
	DWORD dwWritten;
	WriteFile(hSerial, text, (DWORD)strlen(text), &dwWritten, NULL);
}

int start_katago() {
	SECURITY_ATTRIBUTES saAttr = { sizeof(SECURITY_ATTRIBUTES), NULL, TRUE };
    HANDLE hChildStd_IN_Rd = NULL, hChildStd_OUT_Wr = NULL;
    
    if (!CreatePipe(&hChildStd_OUT_Rd, &hChildStd_OUT_Wr, &saAttr, 0)) return 0;
    SetHandleInformation(hChildStd_OUT_Rd, HANDLE_FLAG_INHERIT, 0);
    
    if (!CreatePipe(&hChildStd_IN_Rd, &hChildStd_IN_Wr, &saAttr, 0)) return 0;
    SetHandleInformation(hChildStd_IN_Wr, HANDLE_FLAG_INHERIT, 0);
    
    PROCESS_INFORMATION piProcInfo;
    STARTUPINFOA siStartInfo;
    ZeroMemory(&piProcInfo, sizeof(PROCESS_INFORMATION));
    ZeroMemory(&siStartInfo, sizeof(STARTUPINFOA));
    siStartInfo.cb = sizeof(STARTUPINFOA);
    siStartInfo.hStdError = NULL;
    siStartInfo.hStdOutput = hChildStd_OUT_Wr;
    siStartInfo.hStdInput = hChildStd_IN_Rd;
    siStartInfo.dwFlags |= STARTF_USESTDHANDLES;
    
    char cmdLine[1024];
    snprintf(cmdLine, sizeof(cmdLine), "\"%s\" gtp -model \"%s\" -config \"%s\" -override-config maxTime=%d,allowResignation=false", KATAGO_PATH, MODEL_PATH, CONFIG_PATH, MAX_THINK_SECONDS);
    // "katago.exe" gtp -model "kata1-b18c384nbt-s9791399168-d4261348054.bin.gz" -config "gtp_custom.cfg" -override-config maxTime=3,allowResignation=false
    
    BOOL bSuccess = CreateProcessA(NULL, cmdLine, NULL, NULL, TRUE, 0, NULL, NULL, &siStartInfo, &piProcInfo);
    CloseHandle(hChildStd_OUT_Wr);
    CloseHandle(hChildStd_IN_Rd);
    
    if (!bSuccess) return 0;
    CloseHandle(piProcInfo.hProcess);
    CloseHandle(piProcInfo.hThread);
    return 1;
}

int read_line(char *buf, int max_len) {
	int idx = 0;
	char ch;
	DWORD dwRead;
	while (idx < max_len - 1) {
		if (!ReadFile(hChildStd_OUT_Rd, &ch, 1, &dwRead, NULL) || dwRead == 0) break;
		if (ch == '\r') continue;
		if (ch == '\n') {
			buf[idx] = '\0';
			return 1;
		}
		buf[idx++] = ch;
	}
	buf[idx] = '\0';
	return idx > 0;
}

void send_gtp(const char *cmd, char *response, size_t max_len) {
	char send_buf[256];
	snprintf(send_buf, sizeof(send_buf), "%s\n", cmd);
	DWORD dwWritten;
    WriteFile(hChildStd_IN_Wr, send_buf, (DWORD)strlen(send_buf), &dwWritten, NULL);
    
    response[0] = '\0';
    char line[256];
    while (read_line(line, sizeof(line))) {
    	if (strlen(line) == 0) break;
    	strncat(response, line, max_len - strlen(response) - 1);
	}
	
	printf("[KataGo]: %s\n", response);
}

int main(void) {
	SetConsoleOutputCP(65001);
	
	printf("========== Initializing serial port %s... ==========\n", COM_PORT);
	if (!init_serial(COM_PORT)) {
		printf("!!!!!!!!!! Serial port failed! Please check TTL, and no other program (PuTTY) occupy. !!!!!!!!!!\n");
		return 1;
	}
	
	printf("========== Starting KataGo... ==========\n");
	if (!start_katago()) {
		printf("!!!!!!!!!! KataGo Failed! Check this program and katago.exe in the same folder. !!!!!!!!!!\n");
		CloseHandle(hSerial);
		return 1;
	}
	
	char resp[512], pic_input[32], tx_buf[64];
	
	send_gtp("boardsize 9", resp, sizeof(resp));
	send_gtp("clear_board", resp, sizeof(resp));
	send_gtp("komi 5.5", resp, sizeof(resp));
	if (resp[0] != '=') {
		printf("!!!!!!!!!! KataGo did not start. Check MODEL_PATH and CONFIG_PATH. !!!!!!!!!!\n");
		CloseHandle(hSerial);
		return 1;
	}
	
	// Drop whatever arrived while KataGo was loading, then ask the board to start in sync.
	PurgeComm(hSerial, PURGE_RXCLEAR);
	serial_write_text("\r\nhello\r\n");
	printf("========== Ready. Waiting for pic18f4520... ==========\n");
	
	while (1) {
		if (!serial_read_line(pic_input, sizeof(pic_input))) {
			printf("!!!!!!!!!! Serial port disconnected. !!!!!!!!!!\n");
			break;
		}
		
		printf("[pic18f4520]: %s\n", pic_input);
		
		if (strncmp("play ", pic_input, 5) == 0) {
			send_gtp(pic_input, resp, sizeof(resp));
			if (resp[0] == '?') printf("!!!!!!!!!! KataGo refused this move: the two boards are different, start a new game. !!!!!!!!!!\n");
		} else if (strncmp("genmove ", pic_input, 8) == 0) {
			send_gtp(pic_input, resp, sizeof(resp));
			if (resp[0] == '=') {
				char *ai_move = resp;
				while (*ai_move == '=' || *ai_move == ' ') ai_move++;
				
				snprintf(tx_buf, sizeof(tx_buf), "%s\r\n", ai_move);
				serial_write_text(tx_buf);
				
				// This is only a hint: take the stone back. allowResignation=false above matters here,
				// because "resign" puts no stone down and undo would remove a real move.
				send_gtp("undo", resp, sizeof(resp));
			}
		} else if (strcmp("clear_board", pic_input) == 0) {
			send_gtp("clear_board", resp, sizeof(resp));
			if (resp[0] == '=') serial_write_text("ready\r\n"); // the board accepts the hint button after this
		}
		
		if (resp[0] == '\0') {
			printf("!!!!!!!!!! KataGo closed unexpectedly. !!!!!!!!!!\n");
			break;
		}
	}
	
	CloseHandle(hSerial);
	CloseHandle(hChildStd_IN_Wr);
    CloseHandle(hChildStd_OUT_Rd);
	return 0;
}
