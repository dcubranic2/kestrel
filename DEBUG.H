/* debug.h - simple debug log to the parallel port (LPT1)
 *
 * In QEMU start with e.g.
 *     -parallel telnet:127.0.0.1:4555,server,nowait
 * and watch the output live in PuTTY (127.0.0.1 port 4555, Telnet or Raw).
 *
 * Usage:
 *     #include "debug.h"
 *     dbg.open();                          // once, at start
 *     dbg.print("fps %d  parts %d", fps, n);   // adds "\r\n" itself
 *     DLOG("x=%.2f", x);                   // same, but adds file:line and
 *                                          // disappears with -DNDEBUG
 */
#ifndef DEBUG_H
#define DEBUG_H

#include <cstdio>

class DebugLog {
public:
    enum Mode { DOS_PRN, DIRECT_PORT };

    DebugLog();
    ~DebugLog();

    /* DOS_PRN:     writes through the DOS device PRN (BIOS does the strobe)
       DIRECT_PORT: writes to the LPT1 registers with outportb (faster,
                    works even if DOS printer output is redirected)        */
    bool open(Mode mode = DOS_PRN, int port = 0x378);
    void close();

    void print(const char *fmt, ...) __attribute__((format(printf, 2, 3)));
    void write(const char *s);           /* raw text, no newline added */
    void hex(const void *data, int len); /* hex dump, 16 bytes per line */
    void separator();                    /* "-----..." line */

    bool enabled;      /* set false to mute without removing calls */
    bool counter;      /* prefix each line with a running number   */

private:
    DebugLog(const DebugLog &) = delete;
    DebugLog &operator=(const DebugLog &) = delete;

    void putc_lpt(char c);

    Mode          mode_;
    int           port_;
    std::FILE    *prn_;
    bool          is_open_;
    unsigned long line_no_;
};

extern DebugLog dbg;     /* one global log, ready to use */

#ifdef NDEBUG
  #define DLOG(...) ((void)0)
#else
  #define DLOG(fmt, ...) dbg.print("%s:%d " fmt, __FILE__, __LINE__, ##__VA_ARGS__)
#endif

#endif
