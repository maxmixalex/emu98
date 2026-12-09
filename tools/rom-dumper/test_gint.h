/* Narrow host mock of the gint calls used by the companion. */
#ifndef E98_TEST_GINT_H
#define E98_TEST_GINT_H
#include <stdbool.h>
#include <stdint.h>
#define HWMPU 0
#define HWCALC 3
#define HWROM 5
#define HWFS 11
#define HWMPU_SH7305 2
#define HWCALC_FX9860G_SH4 2
#define HWFS_CASIOWIN 1
#define HW_LOADED 0x80000000u
#define C_WHITE 0
#define C_BLACK 1
#define KEY_EXIT 1
#define KEY_F1 2
#define INTC_USB 3
#define GINT_CALL_SET(p) (p)
#define GINT_CALL_NULL 0
#define GINT_CALL(f) (f)
int gint_world_switch(int (*f)(void));
extern uint32_t gint[16];
typedef int timeout_t;
typedef int usb_interface_t;
typedef int usb_fxlink_header_t;
enum { KEYEV_NONE, KEYEV_DOWN, KEYEV_UP };
typedef struct { int key, type; } key_event_t;
void gint_setrestart(int);
key_event_t pollevent(void);
extern usb_interface_t usb_ff_bulk;
void dsize(char const *, void const *, int *, int *);
void dtext(int, int, int, char const *);
void dclear(int);
void drect(int, int, int, int, int);
void dpixel(int, int, int);
void dupdate(void);
int keydown(int);
key_event_t getkey(void);
timeout_t timeout_make_ms(int);
int timeout_elapsed(timeout_t *);
void sleep_ms(int);
int usb_open(usb_interface_t const **, int);
int usb_is_open(void);
void usb_close(void);
int usb_fxlink_fill_header(usb_fxlink_header_t *, char const *, char const *, int);
int usb_ff_bulk_output(void);
int usb_write_async(int, void const *, int, bool, volatile int *);
int usb_commit_async(int, volatile int *);
int intc_priority(int, int);
void usb_pipe_init_transfers(void);
void sleep(void);
#endif
