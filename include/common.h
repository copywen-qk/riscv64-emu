#ifndef COMMON_H
#define COMMON_H

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

// 基礎類型定義
typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t   i8;
typedef int16_t  i16;
typedef int32_t  i32;
typedef int64_t  i64;

// 記憶體對齊
#define ALIGN(x, align) (((x) + (align) - 1) & ~((align) - 1))

// 位元操作
#define BIT(x) (1ULL << (x))
#define GET_BIT(val, bit) (((val) >> (bit)) & 1)
#define SET_BIT(val, bit) ((val) |= BIT(bit))
#define CLEAR_BIT(val, bit) ((val) &= ~BIT(bit))

// 記憶體大小定義
#define KiB (1024ULL)
#define MiB (1024ULL * KiB)
#define GiB (1024ULL * MiB)

// 日誌系統
typedef enum {
    LOG_DEBUG,
    LOG_INFO,
    LOG_WARN,
    LOG_ERROR,
    LOG_FATAL
} LogLevel;

extern LogLevel g_log_level;

#define LOG(level, fmt, ...) do { \
    if (level >= g_log_level) { \
        const char *level_str[] = {"DEBUG", "INFO", "WARN", "ERROR", "FATAL"}; \
        fprintf(stderr, "[%s] %s:%d: " fmt "\n", \
                level_str[level], __FILE__, __LINE__, ##__VA_ARGS__); \
    } \
} while (0)

#define DEBUG(fmt, ...) LOG(LOG_DEBUG, fmt, ##__VA_ARGS__)
#define INFO(fmt, ...)  LOG(LOG_INFO, fmt, ##__VA_ARGS__)
#define WARN(fmt, ...)  LOG(LOG_WARN, fmt, ##__VA_ARGS__)
#define ERROR(fmt, ...) LOG(LOG_ERROR, fmt, ##__VA_ARGS__)
#define FATAL(fmt, ...) do { \
    LOG(LOG_FATAL, fmt, ##__VA_ARGS__); \
    exit(EXIT_FAILURE); \
} while (0)

// 錯誤處理
#define ASSERT(cond, fmt, ...) do { \
    if (!(cond)) { \
        FATAL("Assertion failed: " #cond "\n" fmt, ##__VA_ARGS__); \
    } \
} while (0)

// 平台檢測
#if defined(__linux__)
    #define PLATFORM_LINUX 1
#elif defined(__APPLE__)
    #define PLATFORM_MACOS 1
#elif defined(_WIN32)
    #define PLATFORM_WINDOWS 1
#else
    #define PLATFORM_UNKNOWN 1
#endif

// 記憶體屏障
#if defined(__GNUC__) || defined(__clang__)
    #define barrier() asm volatile("" ::: "memory")
#else
    #define barrier() 
#endif

// 位元組順序轉換
static inline u16 swap16(u16 x) {
    return (x << 8) | (x >> 8);
}

static inline u32 swap32(u32 x) {
    return ((x & 0x000000ff) << 24) |
           ((x & 0x0000ff00) << 8) |
           ((x & 0x00ff0000) >> 8) |
           ((x & 0xff000000) >> 24);
}

// 特權等級
typedef enum {
    PRIV_U = 0,  // 使用者模式
    PRIV_S = 1,  // 監督者模式
    PRIV_M = 3   // 機器模式
} PrivilegeLevel;

static inline u64 swap64(u64 x) {
    return ((x & 0x00000000000000ffULL) << 56) |
           ((x & 0x000000000000ff00ULL) << 40) |
           ((x & 0x0000000000ff0000ULL) << 24) |
           ((x & 0x00000000ff000000ULL) << 8) |
           ((x & 0x000000ff00000000ULL) >> 8) |
           ((x & 0x0000ff0000000000ULL) >> 24) |
           ((x & 0x00ff000000000000ULL) >> 40) |
           ((x & 0xff00000000000000ULL) >> 56);
}

// 主機位元組順序檢測
static inline bool is_little_endian() {
    union {
        u32 i;
        u8 c[4];
    } test = {0x01020304};
    return test.c[0] == 0x04;
}

// 位元組順序轉換 (根據主機順序)
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    #define le_to_host16(x) (x)
    #define le_to_host32(x) (x)
    #define le_to_host64(x) (x)
    #define host_to_le16(x) (x)
    #define host_to_le32(x) (x)
    #define host_to_le64(x) (x)
#else
    #define le_to_host16(x) swap16(x)
    #define le_to_host32(x) swap32(x)
    #define le_to_host64(x) swap64(x)
    #define host_to_le16(x) swap16(x)
    #define host_to_le32(x) swap32(x)
    #define host_to_le64(x) swap64(x)
#endif

#endif // COMMON_H