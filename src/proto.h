/* FujiAcro wire constants. Made by `make proto` from
   server/internal/proto: do not edit. See docs/PROTOCOL.md. */
#ifndef PROTO_H
#define PROTO_H

/* sizes */
#define PROTO_VERSION   1
#define MAX_FRAME       128
#define MAX_PAYLOAD     125
#define WINDOW          192
#define ACRO_PORT       9917
#define ACRO_APPKEY     21
#define ROOM_LEN        8
#define NAME_LEN        8
#define SEATS           10
#define NO_SEAT         255
#define ROOM_REC        24
#define MAX_ROOMS       8
#define MAX_LEN         64
#define SAY_LEN         65
#define MAX_ACRO        7

/* HELLO */
#define H_VERSION       0
#define H_FLAGS         1
#define H_ROOM          2
#define H_NAME          10
#define H_ID            18
#define H_COLS          20
#define H_HIST          21
#define H_CAPS          22
#define H_PLAT          23
#define HELLO_LEN       24
#define HELLO_WATCH     1
#define CAP_UPPER       1
#define CAP_FEW         2

/* platforms */
#define PLAT_TEST       0
#define PLAT_ATARI      1
#define PLAT_APPLE2     2
#define PLAT_COCO       3
#define PLAT_COCO3      4
#define PLAT_MSDOS      5
#define PLAT_ADAM       6
#define PLAT_ZXSPECTRUM 7
#define PLAT_H89        8
#define PLAT_INTV       9
#define PLAT_ODYSSEY2   10

/* client -> server */
#define SC_HELLO        72
#define SC_ROOMS        84
#define SC_ACT          65
#define SC_RESYNC       82
#define SC_CREDIT       67
#define SC_PING         80
#define SC_BYE          66
#define SC_ROWS         71
#define CREDIT_QUIET    1

/* server -> client */
#define CS_PATCH        81
#define CS_COMMIT       77
#define CS_ROOM         84
#define CS_ERROR        69
#define CS_LINE         76

/* LINE */
#define L_NUM           0
#define L_STYLE         2
#define L_SEAT          3
#define L_LEAD          4
#define LINE_HDR        5
#define LINE_RESTART    128
#define LINE_AGAIN      64
#define ST_CHAT         0
#define ST_SYSTEM       1
#define ST_NOTE         2
#define ST_DEAL         3
#define ST_ENTRY        4
#define ST_WIN          5
#define ST_RESULT       6
#define N_STYLES        7

/* errors */
#define ERR_NO_ROOM     1
#define ERR_VERSION     2
#define ERR_CAPS        3

/* actions */
#define ACT_SAY         1
#define ACT_START       2
#define ACT_LIST        3
#define ACT_LEAVE       4
#define ACT_SCORE       5

/* phases */
#define PH_WAIT         0
#define PH_WRITE        1
#define PH_VOTE         2
#define PH_RESULT       3
#define PH_OVER         4

/* STATE */
#define O_PHASE         0
#define O_TURN          1
#define O_SEAT          2
#define O_HOST          3
#define O_ROUND         4
#define O_CLOCK         5
#define O_GOAL          6
#define O_NLET          7
#define O_LETTERS       8
#define O_IN            15
#define O_ENTRIES       16
#define O_MINE          17
#define O_VOTE          18
#define O_VOTES         19
#define O_WINNER        20
#define O_SEATS         21
#define SEAT_REC        10
#define STATE_LEN       121
#define S_NAME          0
#define S_FLAGS         8
#define S_SCORE         9
#define SF_USED         1
#define SF_CONN         2
#define SF_BOT          4
#define SF_DONE         8

#endif
