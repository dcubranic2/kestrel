/* debug.cpp - simple debug log to the parallel port (LPT1) */
#include "debug.h"

#include <cstdarg>
#include <cstdio>

#ifdef __DJGPP__
  #include <pc.h>                /* outportb */
#else
  /* lets the file compile on other systems for testing: print to stderr */
  static void outportb(unsigned short port, unsigned char v)
  {
      if (port == 0x378) std::fputc(v, stderr);   /* data port only */
  }
#endif

DebugLog dbg;

DebugLog::DebugLog()
    : enabled(true), counter(false),
      mode_(DOS_PRN), port_(0x378), prn_(nullptr), is_open_(false), line_no_(0)
{
}

DebugLog::~DebugLog()
{
    close();
}

bool DebugLog::open(Mode mode, int port)
{
    close();
    mode_ = mode;
    port_ = port;

    if (mode_ == DOS_PRN) {
        prn_ = std::fopen("PRN", "wb");            /* binary: we send \r\n ourselves */
        if (!prn_) return false;
        std::setvbuf(prn_, nullptr, _IONBF, 0);    /* every byte goes out at once */
    } else {
        outportb(port_ + 2, 0x0C);                 /* control: SELECT + INIT, strobe off */
    }
    is_open_ = true;
    line_no_ = 0;
    write("\r\n=== debug log start ===\r\n");
    return true;
}

void DebugLog::close()
{
    if (!is_open_) return;
    write("=== debug log end ===\r\n");
    if (prn_) {
        std::fclose(prn_);
        prn_ = nullptr;
    }
    is_open_ = false;
}

void DebugLog::putc_lpt(char c)
{
    if (mode_ == DOS_PRN) {
        std::fputc(c, prn_);
    } else {
        outportb(port_, (unsigned char)c);          /* data */
        outportb(port_ + 2, 0x0D);                  /* strobe on  */
        outportb(port_ + 2, 0x0C);                  /* strobe off: byte is sent */
    }
}

void DebugLog::write(const char *s)
{
    if (!is_open_ || !enabled) return;
    while (*s) putc_lpt(*s++);
}

void DebugLog::print(const char *fmt, ...)
{
    if (!is_open_ || !enabled) return;

    char buf[512];
    int n = 0;
    if (counter)
        n = std::snprintf(buf, sizeof buf, "%6lu ", ++line_no_);

    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf + n, sizeof buf - n, fmt, ap);   /* cuts long lines safely */
    va_end(ap);

    write(buf);
    write("\r\n");
}

void DebugLog::hex(const void *data, int len)
{
    if (!is_open_ || !enabled) return;

    const unsigned char *p = (const unsigned char *)data;
    char line[80];
    for (int off = 0; off < len; off += 16) {
        int n = std::snprintf(line, sizeof line, "%04X: ", off);
        for (int i = 0; i < 16; i++) {
            if (off + i < len) n += std::snprintf(line + n, sizeof line - n, "%02X ", p[off + i]);
            else               n += std::snprintf(line + n, sizeof line - n, "   ");
        }
        n += std::snprintf(line + n, sizeof line - n, " ");
        for (int i = 0; i < 16 && off + i < len; i++) {
            unsigned char c = p[off + i];
            line[n++] = (c >= 32 && c < 127) ? (char)c : '.';
        }
        line[n] = 0;
        write(line);
        write("\r\n");
    }
}

void DebugLog::separator()
{
    write("----------------------------------------\r\n");
}
