#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define KATAGO_PATH "katago.exe"
#define MODEL_PATH  "kata1-b18c384nbt-s9791399168-d4261348054.bin.gz"
#define CONFIG_PATH "gtp_custom.cfg" // gtp (Go Text Protocol)

#define COM_PORT "\\\\.\\COM6"
#define BAUD_RATE CBR_9600

#define BOARD_W 9 // x
#define BOARD_H 9 // y

#define EMPTY 0
#define BLACK 1
#define WHITE 2

HANDLE hChildStd_IN_Wr = NULL;
HANDLE hChildStd_OUT_Rd = NULL;
HANDLE hSerial = INVALID_HANDLE_VALUE;

const char XS[] = "ABCDEFGHJ"; // I
int board[BOARD_H][BOARD_W] = {0}; // board[y][x]
int cur_x = BOARD_W / 2, cur_y = BOARD_H / 2;
int turn = BLACK;

const int DY[4] = {-1, 1, 0, 0};
const int DX[4] = {0, 0, -1, 1}; // direction array: up, down, left, right

void check_and_remove_group(int start_y, int start_x, int color) {
	int visited[9][9] = {0};
	int queue_y[81], queue_x[81];
	int head = 0, tail = 0;
	
	queue_y[tail] = start_y;
	queue_x[tail] = start_x;
	tail++;
	visited[start_y][start_x] = 1;
	
	int has_liberty = 0;
	
	while (head < tail) {
		int y = queue_y[head];
		int x = queue_x[head];
		head++;
		
		for (int i = 0; i < 4; i++) {
			int ny = y + DY[i];
			int nx = x + DX[i];
			if (ny < 0 || ny >= 9 || nx < 0 || nx >= 9) continue;
			
			if (board[ny][nx] == 0) {
				has_liberty = 1;
            } else if (board[ny][nx] == color && !visited[ny][nx]) {
				visited[ny][nx] = 1;
				queue_y[tail] = ny;
				queue_x[tail] = nx;
				tail++;
			}
		}
	}
	
	if (!has_liberty) {
		for (int i = 0; i < tail; i++) {
			board[queue_y[i]][queue_x[i]] = 0;
		}
	}
}

void apply_move(int y, int x, int color) {
	board[y][x] = color;
	int opponent = (color == 1) ? 2 : 1;
	
	for (int i = 0; i < 4; i++) {
		int ny = y + DY[i];
		int nx = x + DX[i];
		if (ny >= 0 && ny < 9 && nx >= 0 && nx < 9 && board[ny][nx] == opponent) {
			check_and_remove_group(ny, nx, opponent);
		}
	}
}

void print_board() {
	system("cls");
	printf("\n  A B C D E F G H J\n");
	for (int y = 0; y < BOARD_H; y++) {
		printf("%d ", BOARD_H - y);
		for (int x = 0; x < BOARD_W; x++) {
			if (y == cur_y && x == cur_x) {
				printf("*");
			} else {
				if (board[y][x] == 0) printf(" ");
				if (board[y][x] == 1) printf("1");
				if (board[y][x] == 2) printf("2");
			}
			
			if (x < BOARD_W - 1) {
				printf(" ");
			}
		}
		printf("\n");
	}
	printf("\n");
}

int gtp_to_coord(const char *gtp, int *y, int *x) { // E5 -> (x = 4, y = 4)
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
//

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
    snprintf(cmdLine, sizeof(cmdLine), "\"%s\" gtp -model \"%s\" -config \"%s\"", KATAGO_PATH, MODEL_PATH, CONFIG_PATH);
    // "katago.exe" gtp -model "kata1-b18c384nbt-s9791399168-d4261348054.bin.gz" -config "gtp_custom.cfg"
    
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
	
	char resp[512], cmd[64], pic_input[32], tx_buf[64];
	int y, x;
	
	send_gtp("boardsize 9", resp, sizeof(resp));
	send_gtp("clear_board", resp, sizeof(resp));
	send_gtp("komi 5.5", resp, sizeof(resp));
	
	while (1) {
		print_board();
		printf("========== Waiting pic18f4520 ==========\n");
		
		if (!serial_read_line(pic_input, sizeof(pic_input))) {
			printf("!!!!!!!!!! Serial port disconnected. !!!!!!!!!!\n");
			break;
		}
		
		for (int i = 0; pic_input[i]; i++) {
			pic_input[i] = toupper((unsigned char)pic_input[i]);
		}
		printf("[pic18f4520]: %s\n", pic_input);
		
//		if (strcmp("QUIT", input) == 0) {
//			send_gtp("quit", resp, sizeof(resp));
//			break;
//		}

		if (strncmp("JOY ", pic_input, 4) == 0) {
			gtp_to_coord(&pic_input[4], &cur_y, &cur_x);
			continue;
		} else {
			snprintf(cmd, sizeof(cmd), "play B %s", pic_input);
			send_gtp(cmd, resp, sizeof(resp));
		}
		
		if (resp[0] == '?') {
			serial_write_text("ILLEGAL\r\n");
			continue;
		} else {
			serial_write_text("LEGAL\r\n");
		}
		
		if (strcmp("PASS", pic_input) != 0 && gtp_to_coord(pic_input, &y, &x)) {
			apply_move(y, x, 1);
		}
		
		// KataGo turn
		printf("KataGo Thinking...\n");
		send_gtp("genmove W", resp, sizeof(resp));
		
		char *ai_move = resp;
		while (*ai_move == '=' || *ai_move == ' ') ai_move++;
		printf("KataGo plays at: %s\n", ai_move);
		snprintf(tx_buf, sizeof(tx_buf), "%s\r\n", ai_move);
		serial_write_text(tx_buf);
		
		if (strcmp("RESIGN", ai_move) == 0) {
			printf("KataGo resigns.\n");
			break;
		} else if (strcmp(ai_move, "PASS") != 0 && gtp_to_coord(ai_move, &y, &x)) {
			apply_move(y, x, 2);
		}
	}
	
	CloseHandle(hSerial);
	CloseHandle(hChildStd_IN_Wr);
    CloseHandle(hChildStd_OUT_Rd);
	return 0;
}
