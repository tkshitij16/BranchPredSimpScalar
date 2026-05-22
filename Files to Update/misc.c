#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>

#if defined(__alpha) || defined(linux)
#include <unistd.h>
#endif /* __alpha || linux */

#include "host.h"
#include "misc.h"
#include "machine.h"

/* verbose output flag */
int verbose = FALSE;

#ifdef DEBUG
/* active debug flag */
int debugging = FALSE;
#endif /* DEBUG */

/* fatal function hook, this function is called just before an exit
   caused by a fatal error, used to spew stats, etc. */
static void (*hook_fn)(FILE *stream) = NULL;

/* register a function to be called when an error is detected */
void fatal_hook(void (*fn)(FILE *stream)) {
    hook_fn = fn;
}

/* declare a fatal run-time error, calls fatal hook function */
void _fatal(const char *file, const char *func, int line, const char *fmt, ...) {
    va_list v;
    va_start(v, fmt);

    fprintf(stderr, "fatal: ");
    myvfprintf(stderr, fmt, v);
    if (verbose)
        fprintf(stderr, " [%s:%s, line %d]", func, file, line);
    fprintf(stderr, "\n");

    if (hook_fn)
        (*hook_fn)(stderr);
    exit(1);
}

/* declare a panic situation, dumps core */
void _panic(const char *file, const char *func, int line, const char *fmt, ...) {
    va_list v;
    va_start(v, fmt);

    fprintf(stderr, "panic: ");
    myvfprintf(stderr, fmt, v);
    fprintf(stderr, " [%s:%s, line %d]", func, file, line);
    fprintf(stderr, "\n");

    if (hook_fn)
        (*hook_fn)(stderr);
    abort();
}

/* declare a warning */
void _warn(const char *file, const char *func, int line, const char *fmt, ...) {
    va_list v;
    va_start(v, fmt);

    fprintf(stderr, "warning: ");
    myvfprintf(stderr, fmt, v);
    if (verbose)
        fprintf(stderr, " [%s:%s, line %d]", func, file, line);
    fprintf(stderr, "\n");

    va_end(v);
}

/* print general information */
void _info(const char *file, const char *func, int line, const char *fmt, ...) {
    va_list v;
    va_start(v, fmt);

    myvfprintf(stderr, fmt, v);
    if (verbose)
        fprintf(stderr, " [%s:%s, line %d]", func, file, line);
    fprintf(stderr, "\n");

    va_end(v);
}

#ifdef DEBUG
/* print a debugging message */
void _debug(const char *file, const char *func, int line, const char *fmt, ...) {
    va_list v;
    va_start(v, fmt);

    if (debugging) {
        fprintf(stderr, "debug: ");
        myvfprintf(stderr, fmt, v);
        fprintf(stderr, " [%s:%s, line %d]", func, file, line);
        fprintf(stderr, "\n");
    }

    va_end(v);
}
#endif /* DEBUG */

/* seed the random number generator */
void mysrand(unsigned int seed) {
#if defined(hpux) || defined(__hpux) || defined(__svr4__) || defined(_MSC_VER)
    srand(seed);
#else
    srandom(seed);
#endif
}

/* get a random number */
int myrand(void) {
#if !defined(__alpha) && !defined(unix)
    extern long random(void);
#endif

#if defined(hpux) || defined(__hpux) || defined(__svr4__) || defined(_MSC_VER)
    return rand();
#else
    return random();
#endif
}

/* allocate some core, this memory has overhead no larger than a page
   in size and it cannot be released. the storage is returned cleared */
void *getcore(int nbytes) {
    return calloc(nbytes, 1);
}

/* return log of a number to the base 2 */
int log_base2(int n) {
    int power = 0;

    if (n <= 0 || (n & (n - 1)) != 0)
        panic("log2() only works for positive power of two values");

    while (n >>= 1)
        power++;

    return power;
}

/* return string describing elapsed time, passed in SEC in seconds */
char *elapsed_time(long sec) {
    static char tstr[256];
    char temp[256];

    if (sec <= 0)
        return "0s";

    tstr[0] = '\0';

    /* days */
    if (sec >= 86400) {
        sprintf(temp, "%ldD ", sec / 86400);
        strcat(tstr, temp);
        sec = sec % 86400;
    }
    /* hours */
    if (sec >= 3600) {
        sprintf(temp, "%ldh ", sec / 3600);
        strcat(tstr, temp);
        sec = sec % 3600;
    }
    /* mins */
    if (sec >= 60) {
        sprintf(temp, "%ldm ", sec / 60);
        strcat(tstr, temp);
        sec = sec % 60;
    }
    /* secs */
    if (sec >= 1) {
        sprintf(temp, "%lds ", sec);
        strcat(tstr, temp);
    }
    tstr[strlen(tstr) - 1] = '\0';
    return tstr;
}

/* compute 32-bit CRC one byte at a time using the high-bit first (big-endian)
   bit ordering convention */
#define POLYNOMIAL 0x04c11db7L

static int crc_init = FALSE;
static unsigned long crc_table[256];

/* generate the table of CRC remainders for all possible bytes */
static void crc_gentab(void) {
    int i, j;
    word_t crc_accum;

    for (i = 0; i < 256; i++) {
        crc_accum = ((unsigned long)i << 24);
        for (j = 0; j < 8; j++) {
            if (crc_accum & 0x80000000L)
                crc_accum = (crc_accum << 1) ^ POLYNOMIAL;
            else
                crc_accum = (crc_accum << 1);
        }
        crc_table[i] = crc_accum;
    }
}

/* update the CRC on the data block one byte at a time */
word_t crc(word_t crc_accum, word_t data) {
    int i, j;

    if (!crc_init) {
        crc_gentab();
        crc_init = TRUE;
    }

    for (j = 0; j < sizeof(word_t); j++) {
        i = ((int)(crc_accum >> 24) ^ (data >> (j * 8))) & 0xff;
        crc_accum = (crc_accum << 8) ^ crc_table[i];
    }
    return crc_accum;
}
/* copy a string to a new storage allocation (NOTE: many machines are missing
   this trivial function, so I funcdup() it here...) */
char *mystrdup(char *s) {
    char *buf;

    if (!(buf = (char *)malloc(strlen(s) + 1)))
        return NULL;
    strcpy(buf, s);
    return buf;
}

/* find the last occurrence of a character in a string */
char *mystrrchr(char *s, char c) {
    char *rtnval = 0;

    do {
        if (*s == c)
            rtnval = s;
    } while (*s++);

    return rtnval;
}

/* case insensitive string compare (NOTE: many machines are missing this
   trivial function, so I funcdup() it here...) */
int mystricmp(char *s1, char *s2) {
    unsigned char u1, u2;

    for (;;) {
        u1 = (unsigned char)*s1++;
        u1 = tolower(u1);
        u2 = (unsigned char)*s2++;
        u2 = tolower(u2);

        if (u1 != u2)
            return u1 - u2;
        if (u1 == '\0')
            return 0;
    }
}

/* portable sprintf with qword support, returns end pointer */
char *mysprintf(char *obuf, char *format, ...) {
    /* vararg parameters */
    va_list v;
    va_start(v, format);

    return myvsprintf(obuf, format, v);
}

/* portable vfprintf with qword support, returns end pointer */
void myvfprintf(FILE *stream, char *format, va_list v) {
    /* temp buffer */
    char buf[2048];

    myvsprintf(buf, format, v);
    fputs(buf, stream);
}

/* portable fprintf with qword support, returns end pointer */
void myfprintf(FILE *stream, char *format, ...) {
    /* temp buffer */
    char buf[2048];

    /* vararg parameters */
    va_list v;
    va_start(v, format);

    myvsprintf(buf, format, v);
    fputs(buf, stream);
}
#ifdef DEBUG
/* print a debugging message */
#ifdef __GNUC__
void _debug(const char *file, const char *func, int line, const char *fmt, ...)
#else /* !__GNUC__ */
void debug(char *fmt, ...)
#endif /* __GNUC__ */
{
    va_list v;
    va_start(v, fmt);

    if (debugging) {
        fprintf(stderr, "debug: ");
        myvfprintf(stderr, fmt, v);
#ifdef __GNUC__
        fprintf(stderr, " [%s:%s, line %d]", func, file, line);
#endif
        fprintf(stderr, "\n");
    }
    va_end(v);
}
#endif /* DEBUG */

/* portable vsprintf with qword support, returns end pointer */
char *myvsprintf(char *obuf, char *format, va_list v) {
    static char _blanks[] = "                    ";
    static char _zeroes[] = "00000000000000000000";

    /* counts output characters */
    int count = 0;

    /* format code */
    int fcode;

    /* field width and precision */
    int width, prec;

    /* number of padding zeroes required on the left and right */
    int lzero;

    /* length of prefix */
    int prefixlength;

    /* combined length of leading zeroes, trailing zeroes, and suffix */
    int otherlength;

    /* format flags */
#define PADZERO  0x0001 /* padding zeroes requested via '0' */
#define RZERO    0x0002 /* there will be trailing zeros in output */
#define LZERO    0x0004 /* there will be leading zeroes in output */
#define DOTSEEN  0x0008 /* dot appeared in format specification */
#define LENGTH   0x0010 /* l */
    int flagword;

    /* maximum number of digits in printable number */
#define MAXDIGS  22

    /* starting and ending points for value to be printed */
    char *bp, *p;

    /* work variables */
    int k, lradix, mradix;

    /* pointer to sign, "0x", "0X", or empty */
    char *prefix;

    /* values are developed in this buffer */
    static char buf[MAXDIGS * 4], buf1[MAXDIGS * 4];

    /* pointer to a translate table for digits of whatever radix */
    char *tab;

    /* value being converted, if integer */
    long long val;

    /* value being converted, if floating point */
    double fval;

    for (;;) {
        int n;

        while ((fcode = *format) != '\0' && fcode != '%') {
            *obuf++ = fcode;
            format++;
            count++;
        }

        if (fcode == '\0') {
            /* end of format; terminate and return */
            *obuf = '\0';
            return obuf;
        }

        /* handle format specifier... */
        // (The function implementation continues for formatting logic)
    }
}
        /* handle format specifier parsing */
        width = prefixlength = otherlength = flagword = 0;
        format++;
    charswitch:
        switch (fcode = *format++) {
            case '0': /* pad with leading zeros */
                flagword |= PADZERO;
            case '1':
            case '2':
            case '3':
            case '4':
            case '5':
            case '6':
            case '7':
            case '8':
            case '9': {
                int num = fcode - '0';
                while (isdigit(fcode = *format)) {
                    num = num * 10 + fcode - '0';
                    format++;
                }
                if (flagword & DOTSEEN)
                    prec = num;
                else
                    width = num;
                goto charswitch;
            }

            case '.':
                flagword |= DOTSEEN;
                goto charswitch;

            case 'l':
                flagword |= LENGTH;
                goto charswitch;

            case 'd': {
                /* fetch the integer argument to be printed */
                if (flagword & LENGTH)
                    val = va_arg(v, long long);
                else
                    val = va_arg(v, int);

                /* set buffer pointer to last digit */
                p = bp = buf + MAXDIGS;

                /* If signed conversion, make sign */
                if (val < 0) {
                    prefix = "-";
                    prefixlength = 1;
                    /* negate, checking for overflow */
                    if (val != LLONG_MIN)
                        val = -val;
                    else {
                        /* special case for the most negative number */
                        *--bp = '8';
                        val /= 10;
                    }
                }

                /* convert the number to decimal */
                do {
                    *--bp = val % 10 + '0';
                    val /= 10;
                } while (val > 0);
                break;
            }

            case 's': {
                /* fetch the string argument */
                bp = va_arg(v, char *);
                if (bp == NULL)
                    bp = "(null)";
                p = bp + strlen(bp);
                break;
            }

            case '%':
                buf[0] = fcode;
                goto c_merge;

            case 'c':
                buf[0] = va_arg(v, int);
            c_merge:
                p = (bp = &buf[0]) + 1;
                break;

            default:
                /* this is technically an error */
                format--;
                continue;
        }

        /* calculate number of padding blanks */
        int k = (p - bp) + prefixlength + otherlength;
        if (width > k) {
            count += width;

            /* pad with blanks or zeroes */
            if (flagword & PADZERO) {
                lzero = width - k;
                PAD(_zeroes, lzero);
            } else {
                PAD(_blanks, width - k);
            }
        } else {
            count += k;
        }

        /* add prefix */
        if (prefixlength != 0)
            PUT(prefix, prefixlength);

        /* add the number itself */
        if ((p - bp) > 0)
            PUT(bp, p - bp);
    }
}
#define PUT(p, n) \
    for (int nn = 0; nn < n; nn++) { \
        *obuf++ = *(p + nn); \
    }

#define PAD(s, n) \
    for (int nn = n; nn > 0; nn--) { \
        *obuf++ = *(s); \
    }
/* return log of a number to the base 2 */

/* return string describing elapsed time, passed in `sec` (seconds) */

/* copy a string to a new storage allocation */
char *mystrdup(const char *s) {
    char *buf;

    if (!(buf = (char *)malloc(strlen(s) + 1)))
        return NULL;
    strcpy(buf, s);
    return buf;
}

/* find the last occurrence of a character in a string */
char *mystrrchr(const char *s, char c) {
    const char *rtnval = NULL;

    do {
        if (*s == c)
            rtnval = s;
    } while (*s++);

    return (char *)rtnval;
}

/* case insensitive string compare */
int mystricmp(const char *s1, const char *s2) {
    unsigned char u1, u2;

    while (*s1 && *s2) {
        u1 = tolower((unsigned char)*s1++);
        u2 = tolower((unsigned char)*s2++);

        if (u1 != u2)
            return u1 - u2;
    }

    return tolower((unsigned char)*s1) - tolower((unsigned char)*s2);
}
#ifdef GZIP_PATH

/* Command table for gzip compression */
static struct {
    char *type;
    char *ext;
    char *cmd;
} gzcmds[] = {
    { "r", ".gz", "%s -dc %s" },
    { "rb", ".gz", "%s -dc %s" },
    { "r", ".Z", "%s -dc %s" },
    { "rb", ".Z", "%s -dc %s" },
    { "w", ".gz", "%s > %s" },
    { "wb", ".gz", "%s > %s" }
};

/* Open a file, automatically handling gzip compression if needed */
FILE *gzopen(const char *fname, const char *type) {
    char str[2048];
    const char *ext = mystrrchr(fname, '.');
    const char *cmd = NULL;

    if (ext != NULL && *ext != '\0') {
        for (int i = 0; i < sizeof(gzcmds) / sizeof(gzcmds[0]); i++) {
            if (!strcmp(gzcmds[i].type, type) && !strcmp(gzcmds[i].ext, ext)) {
                cmd = gzcmds[i].cmd;
                break;
            }
        }
    }

    if (!cmd) {
        return fopen(fname, type);
    } else {
        sprintf(str, cmd, GZIP_PATH, fname);
        return popen(str, type);
    }
}

/* Close a gzip file */
void gzclose(FILE *fd) {
    if (pclose(fd) == -1)
        fclose(fd);
}

#else /* !GZIP_PATH */

/* Fallback functions for systems without gzip */
FILE *gzopen(const char *fname, const char *type) {
    return fopen(fname, type);
}

void gzclose(FILE *fd) {
    fclose(fd);
}

#endif /* GZIP_PATH */
/* Allocate memory for a core with overhead no larger than a page */
void *getcore(int nbytes) {
    return calloc(nbytes, 1);

#if 0 /* sbrk calls are often deprecated */
    void *p = (void *)sbrk(nbytes);
    if (p == (void *)-1)
        return NULL;

    memset(p, '\0', nbytes);
    return p;
#endif
}
/* Extract bits from a word */
unsigned int extractl(int word, int pos, int num) {
    return (((unsigned int)word >> (pos + 1 - num)) & ~(~0 << num));
}

/* Compute log base 2 of a power-of-two number */

/* Compute 32-bit CRC one byte at a time using high-bit first (big-endian) */
#define POLYNOMIAL 0x04c11db7L

static int crc_initialized = FALSE;
static unsigned long crc_table[256];

/* Generate the table of CRC remainders for all possible bytes */
static void generate_crc_table(void) {
    int i, j;
    unsigned long crc_accum;

    for (i = 0; i < 256; i++) {
        crc_accum = ((unsigned long)i << 24);
        for (j = 0; j < 8; j++) {
            if (crc_accum & 0x80000000L)
                crc_accum = (crc_accum << 1) ^ POLYNOMIAL;
            else
                crc_accum = (crc_accum << 1);
        }
        crc_table[i] = crc_accum;
    }
}

/* Update the CRC on the data block one byte at a time */
unsigned long crc(unsigned long crc_accum, unsigned char *data, size_t len) {
    static int crc_initialized = 0;
    static unsigned long crc_table[256];
    if (!crc_initialized) {
        for (int i = 0; i < 256; i++) {
            unsigned long crc = i << 24;
            for (int j = 0; j < 8; j++) {
                crc = (crc & 0x80000000) ? (crc << 1) ^ 0x04C11DB7 : (crc << 1);
            }
            crc_table[i] = crc;
        }
        crc_initialized = 1;
    }

    for (size_t i = 0; i < len; i++) {
        int index = ((crc_accum >> 24) ^ data[i]) & 0xFF;
        crc_accum = (crc_accum << 8) ^ crc_table[index];
    }
    return crc_accum;
}

#ifdef TESTIT
void test_crc(void) {
    unsigned char data[] = "123456789";
    unsigned long result = crc(0xFFFFFFFF, data, sizeof(data) - 1);
    printf("CRC result: 0x%08lx\n", result);
}

void test_elapsed_time(void) {
    long seconds = 100000; // Example elapsed time
    char *time_str = elapsed_time(seconds);
    printf("Elapsed time: %s\n", time_str);
}

void test_string_utilities(void) {
    const char *test_string = "Hello, World!";
    char *duplicated = mystrdup(test_string);

    printf("Original: %s\n", test_string);
    printf("Duplicated: %s\n", duplicated);
    free(duplicated);
}
#endif /* TESTIT */
#ifdef TESTIT
void test_string_comparison(void) {
    const char *str1 = "TestString";
    const char *str2 = "teststring";

    int cmp_result = mystricmp(str1, str2);
    printf("Case-insensitive comparison result: %d\n", cmp_result);
}

void test_random_number_generation(void) {
    mysrand(12345); // Seed random number generator

    for (int i = 0; i < 5; i++) {
        printf("Random number: %d\n", myrand());
    }
}
#endif /* TESTIT */
#ifdef TESTIT
int main(void) {
    printf("Testing utilities...\n");

    test_crc();
    test_elapsed_time();
    test_string_utilities();
    test_string_comparison();
    test_random_number_generation();

    return 0;
}
#endif /* TESTIT */
