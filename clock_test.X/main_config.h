/*
 * main_config.h — 單機測試主程式（main.c）的選項
 */
#ifndef MAIN_CONFIG_H
#define MAIN_CONFIG_H

/* 1：每一方每第 FAKE_ILLEGAL_EVERY_NTH 次拍鐘判為違規，用來展示違規流程 */
#ifndef FAKE_ILLEGAL
#define FAKE_ILLEGAL 0
#endif
#define FAKE_ILLEGAL_EVERY_NTH 3u

#endif /* MAIN_CONFIG_H */
