/*
 * AIRLINE TICKET BOOKING SYSTEM (version 9)
 * Name   : Danalakota Sushanth Varma
 * Roll No: 26AG1A66E0
 *
 * The project has four modules:
 *   1. FLIGHT BOOKING SYSTEM       view flights, book (flight -> date ->
 *                                  passengers -> seats -> payment), search,
 *                                  view all bookings
 *   2. TICKET CANCELLATION SYSTEM  cancel one passenger or the whole booking
 *   3. TICKET RESCHEDULING SYSTEM  move a booking to another date of the same
 *                                  flight (offered while cancelling)
 *   4. PAYMENT AND REFUND SYSTEM   pay by UPI / card / net banking, reschedule
 *                                  fees, refunds to the original method, and a
 *                                  transaction history
 *
 * Other features
 *   - 12 flights between 5 cities, each with its own timings and days
 *   - 120 seats per flight, tracked per date; every passenger picks a seat
 *   - Limit on seats per booking, full dates, group bookings
 *   - Realistic cutoffs: booking closes 60 minutes before departure,
 *     cancelling and rescheduling close 3 hours before departure
 *   - All data is saved in a file
 *
 * Layout of this file
 *   CORE (used by every module)
 *     1. Settings   2. Data   3. Small helpers   4. Seats   5. Input
 *     6. Dates      7. Flights   8. File handling   9. Screen
 *     10. Asking the user (flight, date, seats)
 *   MODULE 1   MODULE 2   MODULE 3   MODULE 4   main()
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <time.h>

/* ================= 1. Settings ================= */
#define MAXF   12                /* number of flights */
#define MAXG   6                 /* most passengers (seats) in one booking */
#define MAXT   500               /* most tickets that can be stored */
#ifndef ROWS
#define ROWS   20                /* rows of seats in the plane */
#endif
#define COLS   6                 /* seats per row: A B C | D E F */
#define SEATS  (ROWS * COLS)     /* seats on every flight */
#define FIRST_ID 1001            /* first ticket ID */
#define DATES_SHOWN 10           /* upcoming dates listed for a flight */
#define BOXW   46                /* width of framed menus */
#define SEATNAME_LEN 12          /* room for a seat name such as "12A" */
#define METHOD_LEN   40          /* text such as "UPI (name@bank)" */
#define MAXP   2000              /* most payment / refund records */
#define CANCEL_FEE_PERCENT 10    /* % of the amount kept when cancelling */
#ifndef RESCHEDULE_FEE
#define RESCHEDULE_FEE     300   /* Rs. per passenger (0 = free rescheduling) */
#endif
#ifndef RESCHEDULE_CUTOFF_HOURS
#define RESCHEDULE_CUTOFF_HOURS 3   /* rescheduling closes this many hours before departure */
#endif
#ifndef CANCEL_CUTOFF_HOURS
#define CANCEL_CUTOFF_HOURS 3       /* cancelling closes this many hours before departure */
#endif
#ifndef BOOKING_CUTOFF_MINUTES
#define BOOKING_CUTOFF_MINUTES 60   /* booking (and rescheduling onto a flight) closes this many
                                       minutes before departure */
#endif
#define REFUND_TIME  "5-7 working days"
#define DATAFILE     "airline_data.dat"
#define BACKUPFILE   "airline_data.dat.bak"
#define FILE_VERSION 10

/* days of operation (bit flags, same order as struct tm: Sunday = 0) */
#define SUN 1
#define MON 2
#define TUE 4
#define WED 8
#define THU 16
#define FRI 32
#define SAT 64
#define DAILY 127

/* ================= 2. Data ================= */
struct Flight {
    int  no;
    char from[20];
    char to[20];
    char dep[6];                 /* departure time HH:MM */
    char arr[6];                 /* arrival time HH:MM */
    int  price;                  /* Rs. per seat */
    int  days;                   /* days of operation (flags above) */
};

struct Ticket {
    int  id;
    char names[MAXG][30];        /* name of every passenger */
    int  seat[MAXG];             /* seat of every passenger: row * COLS + column */
    int  pActive[MAXG];          /* 1 = confirmed, 0 = cancelled */
    int  flight;                 /* flight number */
    int  passengers;             /* number of passengers on the ticket */
    char date[12];               /* travel date DD-MM-YYYY */
    char booked[20];             /* date & time of booking */
    char method[METHOD_LEN];     /* payment method used (refunds go back to it) */
    int  paid;                   /* total money paid so far (Rs.) */
    int  held;                   /* fare that belongs to confirmed passengers (refundable base) */
    int  fees;                   /* reschedule fees paid - never refunded */
    int  refund;                 /* total refund given so far */
};

struct Flight f[MAXF] = {
    {101, "Hyderabad", "Delhi",     "06:30", "08:50", 5500, DAILY},
    {102, "Hyderabad", "Mumbai",    "09:15", "10:55", 4200, SUN | MON | WED | FRI},
    {103, "Hyderabad", "Bangalore", "12:00", "13:15", 3000, DAILY},
    {104, "Hyderabad", "Chennai",   "15:45", "17:00", 3200, TUE | THU | SAT},
    {105, "Hyderabad", "Kolkata",   "19:30", "21:45", 6000, MON | WED | FRI | SAT},
    {106, "Delhi",     "Hyderabad", "10:00", "12:20", 5600, DAILY},
    {107, "Mumbai",    "Hyderabad", "07:45", "09:25", 4300, SUN | MON | WED | FRI},
    {108, "Bangalore", "Hyderabad", "17:30", "18:45", 3100, DAILY},
    {109, "Mumbai",    "Delhi",     "14:20", "16:30", 5200, SUN | TUE | THU | SAT},
    {110, "Delhi",     "Mumbai",    "18:05", "20:10", 5300, DAILY},
    {111, "Bangalore", "Chennai",   "08:30", "09:30", 2500, MON | WED | FRI},
    {112, "Kolkata",   "Hyderabad", "06:00", "08:15", 6100, SUN | TUE | THU | SAT}
};
struct Ticket t[MAXT];
int n = 0;                       /* tickets stored so far */

struct Payment {                 /* one line of the transaction log */
    int  ticketId;
    char type[8];                /* PAYMENT, FEE (reschedule fee) or REFUND */
    int  amount;                 /* Rs. */
    char method[METHOD_LEN];     /* how it was paid / where it was refunded */
    char txn[16];                /* transaction ID, e.g. PAY100001 */
    char time[20];               /* date & time */
};
struct Payment pay[MAXP];
int np = 0;                      /* transactions stored so far */

/* functions that are used before they are defined (the modules call each other) */
void save(void);
int  sameText(const char *a, const char *b);
void reschedule(int i);                                              /* module 3 */
int  makePayment(int ticketId, int amount, char *method, int size);  /* module 4 */
void chargeFee(int i, int amount);                                   /* module 4 */
const char *refundMoney(int i, int amount);                          /* module 4 */
void printRefundReceipt(int i, int amount, const char *txn);         /* module 4 */

/* ================= 3. Small helpers ================= */
int findFlight(int no) {                           /* index or -1 */
    int i;
    for (i = 0; i < MAXF; i++)
        if (f[i].no == no) return i;
    return -1;
}

int countActive(int i) {                           /* passengers still confirmed */
    int j, c = 0;
    for (j = 0; j < t[i].passengers; j++)
        if (t[i].pActive[j]) c++;
    return c;
}

const char *statusText(int i) {
    return countActive(i) == 0 ? "CANCELLED" : "CONFIRMED";
}

int refundOf(int amount) {                         /* amount left after the cancellation fee */
    return amount * (100 - CANCEL_FEE_PERCENT) / 100;
}

/* removes passenger j from ticket i (later passengers move up one place) */
void removePassenger(int i, int j) {
    int x;
    for (x = j; x < t[i].passengers - 1; x++) {
        strcpy(t[i].names[x], t[i].names[x + 1]);
        t[i].seat[x]    = t[i].seat[x + 1];
        t[i].pActive[x] = t[i].pActive[x + 1];
    }
    t[i].passengers--;
    t[i].names[t[i].passengers][0] = '\0';
    t[i].seat[t[i].passengers]     = 0;
    t[i].pActive[t[i].passengers]  = 0;
}

/* ================= 4. Seats ================= */
void seatName(int s, char out[SEATNAME_LEN]) {     /* 0 -> "1A", 7 -> "2B" */
    snprintf(out, SEATNAME_LEN, "%d%c", s / COLS + 1, 'A' + s % COLS);
}

const char *seatType(int s) {
    int c = s % COLS;
    if (c == 0 || c == COLS - 1) return "Window";
    if (c == 1 || c == COLS - 2) return "Middle";
    return "Aisle";
}

int parseSeat(const char *str) {                   /* "12a" -> seat number, -1 if bad */
    int row;
    char col, extra;
    if (sscanf(str, "%d%c%c", &row, &col, &extra) != 2) return -1;
    col = (char)toupper((unsigned char)col);
    if (row < 1 || row > ROWS || col < 'A' || col >= 'A' + COLS) return -1;
    return (row - 1) * COLS + (col - 'A');
}

int seatTaken(int flightNo, const char *date, int s) {
    int i, j;
    for (i = 0; i < n; i++)
        if (t[i].flight == flightNo && strcmp(t[i].date, date) == 0)
            for (j = 0; j < t[i].passengers; j++)
                if (t[i].pActive[j] && t[i].seat[j] == s) return 1;
    return 0;
}

int freeSeats(int flightNo, const char *date) {    /* seats left on that flight and date */
    int i, j, used = 0;
    for (i = 0; i < n; i++)
        if (t[i].flight == flightNo && strcmp(t[i].date, date) == 0)
            for (j = 0; j < t[i].passengers; j++)
                if (t[i].pActive[j]) used++;
    return SEATS - used;
}

/* ================= 5. Input ================= */
void trim(char *s) {                               /* remove spaces at both ends */
    int len;
    char *p = s;
    while (*p == ' ') p++;
    memmove(s, p, strlen(p) + 1);
    len = (int)strlen(s);
    while (len > 0 && s[len - 1] == ' ') s[--len] = '\0';
}

void readLine(char *s, int size) {
    char buf[100];
    int c;
    if (fgets(buf, sizeof(buf), stdin) == NULL) {  /* input closed: save and quit */
        save();
        exit(0);
    }
    if (strchr(buf, '\n') == NULL)                 /* line too long: drop the rest */
        while ((c = getchar()) != '\n' && c != EOF) ;
    buf[strcspn(buf, "\n")] = '\0';
    strncpy(s, buf, size - 1);
    s[size - 1] = '\0';
    trim(s);
}

int readInt(void) {                                /* whole number >= 0, else -1 */
    char buf[20], *end;
    long x;
    readLine(buf, sizeof(buf));
    if (buf[0] == '\0') return -1;
    x = strtol(buf, &end, 10);
    if (*end != '\0' || x < 0 || x > 1000000) return -1;
    return (int)x;
}

/* keeps asking until the number is between lo and hi (0 = go back if allowed) */
int askNumber(const char *prompt, int lo, int hi, int allowZero) {
    int x;
    while (1) {
        printf("%s", prompt);
        x = readInt();
        if (allowZero && x == 0) return 0;
        if (x >= lo && x <= hi) return x;
        if (allowZero) printf("Please enter %d to %d (or 0 to go back).\n", lo, hi);
        else           printf("Please enter a number from %d to %d.\n", lo, hi);
    }
}

int askYesNo(const char *question) {
    char buf[10];
    while (1) {
        printf("%s (y/n): ", question);
        readLine(buf, sizeof(buf));
        if (sameText(buf, "y") || sameText(buf, "yes")) return 1;
        if (sameText(buf, "n") || sameText(buf, "no"))  return 0;
        printf("Please type y or n.\n");
    }
}

int sameText(const char *a, const char *b) {      /* ignores upper/lower case */
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        a++; b++;
    }
    return *a == *b;
}

int validName(const char *s) {                     /* letters, spaces and . ' - only */
    int i;
    if (strlen(s) < 2 || !isalpha((unsigned char)s[0])) return 0;
    for (i = 0; s[i] != '\0'; i++)
        if (!isalpha((unsigned char)s[i]) && s[i] != ' ' && s[i] != '.' &&
            s[i] != '\'' && s[i] != '-')
            return 0;
    return 1;
}

void titleCase(char *s) {                          /* "meena DEVI" -> "Meena Devi" */
    int i, start = 1;
    for (i = 0; s[i] != '\0'; i++) {
        s[i] = (char)(start ? toupper((unsigned char)s[i]) : tolower((unsigned char)s[i]));
        start = (s[i] == ' ' || s[i] == '.' || s[i] == '\'' || s[i] == '-');
    }
}

/* ================= 6. Dates ================= */
int dateNumber(const char *d) {                    /* DD-MM-YYYY -> YYYYMMDD */
    int dd = 0, mm = 0, yy = 0;
    sscanf(d, "%d-%d-%d", &dd, &mm, &yy);
    return yy * 10000 + mm * 100 + dd;
}

int todayNumber(void) {
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    return (tm->tm_year + 1900) * 10000 + (tm->tm_mon + 1) * 100 + tm->tm_mday;
}

int weekdayOf(const char *date) {                  /* 0 = Sunday ... 6 = Saturday */
    int dd = 0, mm = 0, yy = 0;
    struct tm tmv;
    sscanf(date, "%d-%d-%d", &dd, &mm, &yy);
    memset(&tmv, 0, sizeof(tmv));
    tmv.tm_mday = dd;
    tmv.tm_mon = mm - 1;
    tmv.tm_year = yy - 1900;
    tmv.tm_hour = 12;
    tmv.tm_isdst = -1;
    mktime(&tmv);
    return tmv.tm_wday;
}

const char *dayName(const char *date) {            /* "Wed" for 23-12-2026 */
    static const char *names[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    return names[weekdayOf(date)];
}

void nowText(char *out, int size) {                /* "18-11-2026 19:30" */
    time_t now = time(NULL);
    strftime(out, size, "%d-%m-%Y %H:%M", localtime(&now));
}

/* ================= 7. Flights ================= */
int minutesOf(const char *hhmm) {                  /* "06:30" -> 390 */
    int h = 0, m = 0;
    sscanf(hhmm, "%d:%d", &h, &m);
    return h * 60 + m;
}

void durationText(int k, char *out, int size) {    /* "2h 20m" */
    int d = minutesOf(f[k].arr) - minutesOf(f[k].dep);
    if (d < 0) d += 24 * 60;                       /* lands after midnight */
    snprintf(out, size, "%dh %02dm", d / 60, d % 60);
}

void daysText(int k, char *out, int size) {        /* "Daily" or "Mon Wed Fri" */
    static const char *names[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    int d, len = 0;
    out[0] = '\0';
    if (f[k].days == DAILY) { snprintf(out, size, "Daily"); return; }
    for (d = 0; d < 7; d++)
        if (f[k].days & (1 << d))
            len += snprintf(out + len, size - len, "%s%s", len ? " " : "", names[d]);
}

int departed(int k, const char *date) {            /* has flight k already left on that date? */
    time_t now;
    struct tm *tm;
    if (dateNumber(date) < todayNumber()) return 1;
    if (dateNumber(date) > todayNumber()) return 0;
    now = time(NULL);
    tm = localtime(&now);
    return minutesOf(f[k].dep) <= tm->tm_hour * 60 + tm->tm_min;
}

/* minutes from now until flight k leaves on that date (negative once it has left) */
int minutesToDeparture(int k, const char *date) {
    int dd = 0, mm = 0, yy = 0;
    struct tm tmv;
    time_t now = time(NULL);
    sscanf(date, "%d-%d-%d", &dd, &mm, &yy);
    memset(&tmv, 0, sizeof(tmv));
    tmv.tm_mday = dd;
    tmv.tm_mon = mm - 1;
    tmv.tm_year = yy - 1900;
    tmv.tm_hour = minutesOf(f[k].dep) / 60;
    tmv.tm_min = minutesOf(f[k].dep) % 60;
    tmv.tm_isdst = -1;
    return (int)(difftime(mktime(&tmv), now) / 60);
}

/* rescheduling is allowed only until RESCHEDULE_CUTOFF_HOURS before departure */
int canReschedule(int i) {
    return minutesToDeparture(findFlight(t[i].flight), t[i].date) >= RESCHEDULE_CUTOFF_HOURS * 60;
}

/* fills dates[] with the next dates on which flight k operates (and has not
   departed yet); returns how many were found */
int nextDates(int k, char dates[][12], int max) {
    time_t now = time(NULL);
    struct tm tmv;
    int off, c = 0;
    for (off = 0; off < 120 && c < max; off++) {
        tmv = *localtime(&now);
        tmv.tm_mday += off;
        tmv.tm_hour = 12;
        tmv.tm_min = 0;
        tmv.tm_sec = 0;
        tmv.tm_isdst = -1;
        mktime(&tmv);                              /* fixes day / month overflow */
        if (!(f[k].days & (1 << tmv.tm_wday))) continue;
        strftime(dates[c], 12, "%d-%m-%Y", &tmv);
        if (minutesToDeparture(k, dates[c]) < BOOKING_CUTOFF_MINUTES) continue;   /* closed */
        c++;
    }
    return c;
}

/* ================= 8. File handling ================= */
int hasEnd(const char *s, size_t size) {           /* is the text properly ended? */
    return memchr(s, '\0', size) != NULL;
}

int dataOK(void) {                                 /* is the loaded data sensible? */
    int i, j, i2, j2;
    for (i = 0; i < n; i++) {
        if (t[i].id != FIRST_ID + i || t[i].passengers < 1 || t[i].passengers > MAXG ||
            findFlight(t[i].flight) == -1 ||
            t[i].paid < 0 || t[i].held < 0 || t[i].fees < 0 || t[i].refund < 0)
            return 0;
        if (!hasEnd(t[i].date, sizeof(t[i].date)) || strlen(t[i].date) != 10 ||
            !hasEnd(t[i].booked, sizeof(t[i].booked)) ||
            !hasEnd(t[i].method, sizeof(t[i].method)))
            return 0;
        for (j = 0; j < MAXG; j++)
            if (!hasEnd(t[i].names[j], sizeof(t[i].names[j]))) return 0;
    }
    for (i = 0; i < n; i++)
        for (j = 0; j < t[i].passengers; j++) {
            if (!t[i].pActive[j]) continue;
            if (t[i].seat[j] < 0 || t[i].seat[j] >= SEATS) return 0;
            for (i2 = 0; i2 <= i; i2++)            /* no seat may be used twice */
                for (j2 = 0; j2 < t[i2].passengers; j2++) {
                    if (i2 == i && j2 >= j) break;
                    if (t[i2].pActive[j2] && t[i2].flight == t[i].flight &&
                        strcmp(t[i2].date, t[i].date) == 0 &&
                        t[i2].seat[j2] == t[i].seat[j])
                        return 0;
                }
        }
    for (i = 0; i < np; i++)                       /* the transaction log */
        if (pay[i].ticketId < FIRST_ID || pay[i].ticketId >= FIRST_ID + n ||
            pay[i].amount < 0 ||
            !hasEnd(pay[i].type, sizeof(pay[i].type)) ||
            !hasEnd(pay[i].method, sizeof(pay[i].method)) ||
            !hasEnd(pay[i].txn, sizeof(pay[i].txn)) ||
            !hasEnd(pay[i].time, sizeof(pay[i].time)))
            return 0;
    return 1;
}

void save(void) {
    int head[2] = {FILE_VERSION, (int)sizeof(struct Ticket)};
    FILE *fp = fopen(DATAFILE, "wb");
    if (fp == NULL) { printf("Warning: could not save data.\n"); return; }
    fwrite(head, sizeof(int), 2, fp);
    fwrite(&n, sizeof(int), 1, fp);
    fwrite(t, sizeof(struct Ticket), n, fp);
    fwrite(&np, sizeof(int), 1, fp);
    fwrite(pay, sizeof(struct Payment), np, fp);
    fclose(fp);
}

void load(void) {
    int head[2], count, pcount, ok = 0, otherVersion = 0;
    FILE *fp = fopen(DATAFILE, "rb");
    if (fp == NULL) return;                        /* first run: nothing saved yet */

    if (fread(head, sizeof(int), 2, fp) == 2) {
        if (head[0] != FILE_VERSION || head[1] != (int)sizeof(struct Ticket))
            otherVersion = 1;
        else if (fread(&count, sizeof(int), 1, fp) == 1 && count >= 0 && count <= MAXT &&
                 fread(t, sizeof(struct Ticket), count, fp) == (size_t)count &&
                 fread(&pcount, sizeof(int), 1, fp) == 1 && pcount >= 0 && pcount <= MAXP &&
                 fread(pay, sizeof(struct Payment), pcount, fp) == (size_t)pcount) {
            n = count;
            np = pcount;
            ok = dataOK();
        }
    }
    fclose(fp);
    if (ok) return;

    n = 0;                                         /* start fresh, but keep the old file */
    np = 0;
    if (otherVersion) printf("The saved file was made by a different version of this program.\n");
    else              printf("The saved file is damaged and cannot be read.\n");
    remove(BACKUPFILE);
    if (rename(DATAFILE, BACKUPFILE) == 0)
        printf("It has been kept as %s. Starting with no bookings.\n", BACKUPFILE);
    else
        printf("Starting with no bookings.\n");
}

/* ================= 9. Screen ================= */
void heading(const char *title) {
    printf("\n---------- %s ----------\n", title);
}

void ruler(char c, int len) {
    while (len-- > 0) putchar(c);
    putchar('\n');
}

void boxBorder(void) {
    int i;
    putchar('+');
    for (i = 0; i < BOXW + 2; i++) putchar('-');
    printf("+\n");
}

void boxTop(const char *title) {
    printf("\n");
    boxBorder();
    printf("| %-*s |\n", BOXW, title);
    boxBorder();
}

void boxLine(const char *text) { printf("| %-*s |\n", BOXW, text); }
void boxEnd(void)              { boxBorder(); }

void showFlights(void) {                           /* the timetable */
    int k;
    char dur[12], days[40];
    printf("\nFlight From       To         Departs Arrives Duration Fare    Days\n");
    ruler('-', 78);
    for (k = 0; k < MAXF; k++) {
        durationText(k, dur, sizeof(dur));
        daysText(k, days, sizeof(days));
        printf("%-6d %-10s %-10s %-7s %-7s %-8s Rs.%-5d %s\n", f[k].no, f[k].from,
               f[k].to, f[k].dep, f[k].arr, dur, f[k].price, days);
    }
}

void showDates(int k, char dates[][12], int count, const char *curDate) {
    int i, left;
    printf("\nUpcoming dates for flight %d (%s -> %s, departs %s)\n\n",
           f[k].no, f[k].from, f[k].to, f[k].dep);
    printf("Booking closes %d minutes before departure.\n\n", BOOKING_CUTOFF_MINUTES);
    printf(" No.  Date              Seats left\n");
    ruler('-', 40);
    for (i = 0; i < count; i++) {
        left = freeSeats(f[k].no, dates[i]);
        printf(" %-4d %s %-12s ", i + 1, dayName(dates[i]), dates[i]);
        if (left == 0) printf("FULL");
        else           printf("%d", left);
        if (curDate != NULL && strcmp(dates[i], curDate) == 0)
            printf("   <- your current booking");
        printf("\n");
    }
}

/* [ ] free   [X] taken   [*] seats chosen so far in this booking */
void showSeatMap(int k, const char *date, const int picked[], int pickedCount) {
    int r, c, s, p, mine;
    printf("\nSEAT MAP - Flight %d (%s -> %s) on %s %s\n",
           f[k].no, f[k].from, f[k].to, dayName(date), date);
    printf("[ ] free    [X] taken    [*] your choice\n");
    printf("Window: A, F    Middle: B, E    Aisle: C, D\n\n");
    printf("      ");
    for (c = 0; c < COLS; c++) {
        if (c == COLS / 2) printf("   ");
        printf(" %c   ", 'A' + c);
    }
    printf("\n");
    for (r = 0; r < ROWS; r++) {
        printf("%3d   ", r + 1);
        for (c = 0; c < COLS; c++) {
            if (c == COLS / 2) printf("|  ");
            s = r * COLS + c;
            mine = 0;
            for (p = 0; p < pickedCount; p++)
                if (picked[p] == s) mine = 1;
            if (mine)                              printf("[*]  ");
            else if (seatTaken(f[k].no, date, s))  printf("[X]  ");
            else                                   printf("[ ]  ");
        }
        printf("\n");
    }
}

void printPassengers(const struct Ticket *p, const char *indent) {
    int j;
    char sn[SEATNAME_LEN];
    for (j = 0; j < p->passengers; j++) {
        seatName(p->seat[j], sn);
        printf("%s%d. %-20s Seat %-4s (%s)\n", indent, j + 1, p->names[j],
               sn, seatType(p->seat[j]));
    }
}

void printFlightTimes(int k, const char *indent) { /* Departs 06:30 | Arrives 08:50 (2h 20m) */
    char dur[12];
    durationText(k, dur, sizeof(dur));
    printf("%sDeparts %s | Arrives %s (%s)\n", indent, f[k].dep, f[k].arr, dur);
}

void printTicket(int i) {
    int k = findFlight(t[i].flight);
    printf("\n");
    ruler('=', 46);
    printf(" Ticket ID   : %d\n", t[i].id);
    printf(" Status      : %s\n", statusText(i));
    printf(" Route       : %s -> %s\n", f[k].from, f[k].to);
    printf(" Flight      : %d\n", t[i].flight);
    printf(" Timings     : ");
    printFlightTimes(k, "");
    printf(" Travel date : %s %s\n", dayName(t[i].date), t[i].date);
    printf(" Booked on   : %s\n", t[i].booked);
    printf(" Paid via    : %s\n", t[i].method);
    printf(" Passengers  :\n");
    printPassengers(&t[i], "    ");
    printf(" Amount paid : Rs. %d\n", t[i].paid);
    if (t[i].fees > 0)
        printf(" Resch. fees : Rs. %d (not refundable)\n", t[i].fees);
    if (t[i].refund > 0)
        printf(" Refunded    : Rs. %d\n", t[i].refund);
    ruler('=', 46);
}

/* ================= 10. Asking the user ================= */
int askFlight(void) {                              /* flight index, -1 = go back */
    int no = askNumber("Enter flight number (0 to go back): ",
                       f[0].no, f[MAXF - 1].no, 1);
    if (no == 0) return -1;
    return findFlight(no);
}

int askTicket(void) {                              /* ticket index, -1 = go back */
    int id;
    if (n == 0) { printf("No bookings yet.\n"); return -1; }
    while (1) {
        printf("Enter Ticket ID (0 to go back): ");
        id = readInt();
        if (id == 0) return -1;
        if (id >= FIRST_ID && id < FIRST_ID + n) return id - FIRST_ID;
        printf("No ticket found with that ID. Please try again.\n");
    }
}

/*
 * Lists the upcoming dates of flight k and lets the user choose one that has
 * at least `need` seats left.
 *   curDate   : the current travel date when rescheduling (NULL when booking)
 *   canSwitch : 1 when booking - a full date may lead to another flight
 * Returns 1 and fills dateOut, or 0 if the user goes back / wants another flight.
 */
int pickDate(int k, int need, const char *curDate, int canSwitch, char *dateOut) {
    int c, ch, left;
    char dates[DATES_SHOWN][12];

    while (1) {
        c = nextDates(k, dates, DATES_SHOWN);
        if (c == 0) {
            printf("No upcoming dates for this flight.\n");
            return 0;
        }
        showDates(k, dates, c, curDate);
        printf("\n");
        ch = askNumber(canSwitch ? "Choose a date (0 to choose another flight): "
                                 : "Choose a new date (0 to go back): ", 1, c, 1);
        if (ch == 0) return 0;

        if (curDate != NULL && strcmp(dates[ch - 1], curDate) == 0) {
            printf("That is your current travel date. Please choose a different date.\n");
            continue;
        }
        left = freeSeats(f[k].no, dates[ch - 1]);
        if (left >= need) {
            strcpy(dateOut, dates[ch - 1]);
            return 1;
        }
        if (left == 0)
            printf("\nSorry, flight %d is full on %s.\n", f[k].no, dates[ch - 1]);
        else
            printf("\nSorry, flight %d has only %d seat(s) left on %s.\n",
                   f[k].no, left, dates[ch - 1]);
        if (!canSwitch) {
            printf("Please choose another date.\n");
        } else {
            printf("There is only one flight on this route, so choosing another\n");
            printf("flight will change your route.\n");
            if (askYesNo("Would you like to choose another flight?")) return 0;
        }
    }
}

/* Like a travel app: timetable -> choose a flight -> choose one of its dates.
   Returns 1 and fills *kOut (flight index) and dateOut, or 0 if the user goes back. */
int pickFlightAndDate(int need, int *kOut, char *dateOut) {
    int k;
    while (1) {
        showFlights();
        printf("\n");
        k = askFlight();
        if (k == -1) return 0;
        if (pickDate(k, need, NULL, 1, dateOut)) {
            *kOut = k;
            return 1;
        }
    }
}

/* Every passenger chooses his / her own seat from the map.
   Returns 1 when done, 0 if the user goes back. */
int chooseSeats(char names[][30], int count, int k, const char *date, int seats[]) {
    int i, j, s, used;
    char buf[30], sn[SEATNAME_LEN], prompt[100];

    showSeatMap(k, date, seats, 0);
    for (i = 0; i < count; i++) {
        while (1) {
            snprintf(prompt, sizeof(prompt),
                     "Seat for %s (e.g. 12A, MAP to view seats, 0=back): ", names[i]);
            printf("%s", prompt);
            readLine(buf, sizeof(buf));

            if (strcmp(buf, "0") == 0) return 0;
            if (sameText(buf, "map")) { showSeatMap(k, date, seats, i); continue; }

            s = parseSeat(buf);
            if (s == -1) {
                printf("Please enter a seat like 12A (row 1-%d, seat A-%c).\n",
                       ROWS, 'A' + COLS - 1);
                continue;
            }
            if (seatTaken(f[k].no, date, s)) {
                printf("Seat %s is already booked. Please choose another seat.\n", buf);
                continue;
            }
            used = 0;
            for (j = 0; j < i; j++)
                if (seats[j] == s) used = 1;
            if (used) {
                printf("You have already chosen seat %s for another passenger.\n", buf);
                continue;
            }
            seats[i] = s;
            seatName(s, sn);
            printf("Seat %s (%s) selected for %s.\n", sn, seatType(s), names[i]);
            break;
        }
    }
    return 1;
}

/* ==========================================================================
 *  MODULE 1 : FLIGHT BOOKING SYSTEM
 *  View flights, book a ticket (flight -> date -> passengers -> seats ->
 *  payment), search a ticket, view all bookings
 * ========================================================================== */

void viewFlights(void) {
    heading("AVAILABLE FLIGHTS");
    showFlights();
    printf("\nChoose 'Book Ticket' to see the dates and seats left.\n");
}

void bookTicket(void) {
    int k, s, i, j, left, dup, fare;
    char date[12], method[METHOD_LEN], raw[100];
    struct Ticket *p;

    if (n >= MAXT) { printf("Sorry, no more bookings can be stored.\n"); return; }

    heading("BOOK TICKET");
    if (!pickFlightAndDate(1, &k, date)) return;
    left = freeSeats(f[k].no, date);

    /* number of passengers: checked against the limit and the seats left */
    printf("\nYou can book up to %d seats at a time. Seats left on this flight: %d\n",
           MAXG, left);
    while (1) {
        printf("Number of passengers (0 to go back): ");
        s = readInt();
        if (s == 0) return;
        if (s < 0)    { printf("Please enter a number.\n"); continue; }
        if (s > MAXG) { printf("You can book a maximum of %d seats at a time.\n", MAXG); continue; }
        if (s > left) { printf("Only %d seat(s) are left on this flight.\n", left); continue; }
        break;
    }

    /* names */
    p = &t[n];
    memset(p, 0, sizeof(struct Ticket));
    for (i = 0; i < s; i++) {
        while (1) {
            printf("Passenger %d name: ", i + 1);
            readLine(raw, sizeof(raw));
            if (strlen(raw) >= sizeof(p->names[i])) {
                printf("That name is too long (maximum %d characters).\n",
                       (int)sizeof(p->names[i]) - 1);
                continue;
            }
            strcpy(p->names[i], raw);
            if (!validName(p->names[i])) {
                printf("Please enter a valid name (letters, spaces, . ' and - only).\n");
                continue;
            }
            titleCase(p->names[i]);
            dup = 0;
            for (j = 0; j < i; j++)
                if (sameText(p->names[i], p->names[j])) dup = 1;
            if (dup) {
                printf("This name is already added. Enter a different name.\n");
                continue;
            }
            break;
        }
        p->pActive[i] = 1;
    }
    p->passengers = s;

    /* seats */
    if (!chooseSeats(p->names, s, k, date, p->seat)) {
        printf("Booking cancelled.\n");
        return;
    }

    /* summary */
    fare = s * f[k].price;
    heading("BOOKING SUMMARY");
    printf("Route      : %s -> %s\n", f[k].from, f[k].to);
    printf("Flight     : %d\n", f[k].no);
    printf("Timings    : ");
    printFlightTimes(k, "");
    printf("Date       : %s %s\n", dayName(date), date);
    printf("Passengers :\n");
    printPassengers(p, "   ");
    printf("Total fare : Rs. %d (%d x Rs. %d)\n", fare, s, f[k].price);

    if (!askYesNo("\nProceed to payment?")) {
        printf("Booking discarded. No money charged.\n");
        return;
    }

    /* the booking is confirmed only after the payment succeeds (module 4) */
    if (!makePayment(FIRST_ID + n, fare, method, sizeof(method))) {
        printf("Payment not completed. Your booking is NOT confirmed and no money was charged.\n");
        return;
    }

    p->id = FIRST_ID + n;
    p->flight = f[k].no;
    strcpy(p->date, date);
    nowText(p->booked, sizeof(p->booked));
    snprintf(p->method, sizeof(p->method), "%s", method);
    p->paid = fare;
    p->held = fare;
    n++;
    save();

    heading("BOOKING CONFIRMED");
    printTicket(n - 1);
}

void searchTicket(void) {
    int i;
    heading("SEARCH TICKET");
    i = askTicket();
    if (i != -1) printTicket(i);
}

void showAllBookings(void) {
    int i, k;
    heading("ALL BOOKINGS");
    if (n == 0) { printf("No bookings yet.\n"); return; }
    for (i = 0; i < n; i++) {
        k = findFlight(t[i].flight);
        printf("\nTicket %d | Flight %d (%s -> %s) | %s %s | %s\n", t[i].id, t[i].flight,
               f[k].from, f[k].to, dayName(t[i].date), t[i].date, statusText(i));
        printf("   Booked on %s | Paid via %s\n", t[i].booked, t[i].method);
        printPassengers(&t[i], "   ");
    }
}

/* ==========================================================================
 *  MODULE 2 : TICKET CANCELLATION SYSTEM
 *  Cancel one passenger of a group, or the whole booking (allowed until
 *  CANCEL_CUTOFF_HOURS before departure). Before cancelling a
 *  whole booking the passenger is told about rescheduling (module 3).
 *  The refund itself is handled by module 4.
 * ========================================================================== */

void cancelOnePassenger(int i) {
    int j, num, share, back;
    char q[100], line[80], who[30], sn[SEATNAME_LEN];
    const char *txn;

    boxTop("SELECT PASSENGER");
    for (j = 0; j < t[i].passengers; j++) {
        seatName(t[i].seat[j], sn);
        snprintf(line, sizeof(line), "%d. %s (Seat %s)", j + 1, t[i].names[j], sn);
        boxLine(line);
    }
    boxEnd();

    num = askNumber("Enter passenger number (0 to go back): ", 1, t[i].passengers, 1);
    if (num == 0) { printf("No changes made. Your booking is safe.\n"); return; }
    j = num - 1;
    strcpy(who, t[i].names[j]);

    share = t[i].held / countActive(i);            /* this passenger's part of the fare */
    back  = refundOf(share);
    printf("\nRefund for %s: Rs. %d after %d%% cancellation fee.\n",
           who, back, CANCEL_FEE_PERCENT);
    snprintf(q, sizeof(q), "Are you sure that you want to cancel %s's ticket?", who);
    if (!askYesNo(q)) {
        printf("Cancellation stopped. Your booking is safe.\n");
        return;
    }

    removePassenger(i, j);                         /* name and seat are freed */
    t[i].held -= share;
    txn = refundMoney(i, back);                    /* module 4 */
    save();

    heading("PASSENGER CANCELLED");
    printf("%s's ticket is cancelled and removed from this booking.\n", who);
    printf("The seat is now free for other passengers to book.\n");
    printTicket(i);
    printRefundReceipt(i, back, txn);
}

void doCancelWhole(int i) {
    int j, back = refundOf(t[i].held);
    const char *txn;

    for (j = 0; j < t[i].passengers; j++)
        t[i].pActive[j] = 0;                       /* all seats are freed */
    t[i].held = 0;
    txn = refundMoney(i, back);                    /* module 4 */
    save();

    heading("TICKET CANCELLED");
    printTicket(i);
    printRefundReceipt(i, back, txn);
}

void cancelWholeTicket(int i) {
    int ch, people = t[i].passengers;

    heading("YOUR BOOKING");
    printTicket(i);

    if (canReschedule(i)) {
        /* tell the passenger about rescheduling BEFORE asking about cancelling */
        printf("\nBefore you cancel: you can reschedule this booking to another date.\n");
        if (RESCHEDULE_FEE > 0) {
            printf("The destination and the ticket price stay the same; only a reschedule\n");
            printf("fee of Rs. %d (%d x Rs. %d, not refundable) is charged.\n",
                   RESCHEDULE_FEE * people, people, RESCHEDULE_FEE);
        } else {
            printf("The destination and the ticket price stay the same, and there is\n");
            printf("no extra charge for rescheduling.\n");
        }
        printf("(Rescheduling is possible up to %d hours before departure.)\n",
               RESCHEDULE_CUTOFF_HOURS);

        boxTop("RESCHEDULE OR CANCEL");
        boxLine("1. Reschedule my booking");
        boxLine("2. Cancel my booking");
        boxEnd();
        ch = askNumber("Enter your choice (0 to keep booking): ", 1, 2, 1);

        if (ch == 0) { printf("No changes made. Your booking is safe.\n"); return; }
        if (ch == 1) { reschedule(i); return; }    /* module 3 */
    } else {
        printf("\nRescheduling is closed: it is allowed only up to %d hours before departure.\n",
               RESCHEDULE_CUTOFF_HOURS);
    }

    /* the passenger wants to cancel: confirm, then let him do it */
    printf("\nRefund if you cancel: Rs. %d after %d%% cancellation fee.\n",
           refundOf(t[i].held), CANCEL_FEE_PERCENT);
    if (t[i].fees > 0)
        printf("Reschedule fees already paid (Rs. %d) are not refundable.\n", t[i].fees);
    if (askYesNo("Are you sure that you want to cancel the ticket?"))
        doCancelWhole(i);
    else
        printf("Cancellation stopped. Your booking is safe.\n");
}

void cancelTicket(void) {
    int i, a, ch, k;

    heading("CANCEL TICKET");
    i = askTicket();
    if (i == -1) return;

    a = countActive(i);
    k = findFlight(t[i].flight);
    if (a == 0) { printf("This ticket is already cancelled.\n"); return; }
    if (departed(k, t[i].date)) {
        printf("This flight has already departed. The ticket cannot be changed.\n");
        return;
    }
    if (minutesToDeparture(k, t[i].date) < CANCEL_CUTOFF_HOURS * 60) {
        printf("Cancellation is closed: it is allowed only up to %d hours before departure.\n",
               CANCEL_CUTOFF_HOURS);
        return;
    }

    if (a > 1) {                                   /* group ticket: what to cancel? */
        printf("\nTicket %d | Flight %d (%s -> %s) | %s | %d passengers\n",
               t[i].id, t[i].flight, f[k].from, f[k].to, t[i].date, a);
        boxTop("CANCELLATION OPTIONS");
        boxLine("1. Cancel selected passenger");
        boxLine("2. Cancel entire booking");
        boxEnd();
        ch = askNumber("Enter your choice (0 to go back): ", 1, 2, 1);
        if (ch == 0) { printf("No changes made. Your booking is safe.\n"); return; }
        if (ch == 1) { cancelOnePassenger(i); return; }
    }
    cancelWholeTicket(i);
}

/* ==========================================================================
 *  MODULE 3 : TICKET RESCHEDULING SYSTEM
 *  Moves a booking to another date of the SAME flight (same destination, same
 *  ticket price). Reached from the cancel screen, and only until
 *  RESCHEDULE_CUTOFF_HOURS before departure. A reschedule fee (if any) is
 *  charged through module 4.
 * ========================================================================== */

void reschedule(int i) {
    int k, j, keep, a = t[i].passengers, newSeat[MAXG];
    int fee = RESCHEDULE_FEE * a;
    char d[12], sn[SEATNAME_LEN];

    heading("RESCHEDULE TICKET");
    if (!canReschedule(i)) {
        printf("Rescheduling is closed: it is allowed only up to %d hours before departure.\n",
               RESCHEDULE_CUTOFF_HOURS);
        return;
    }
    k = findFlight(t[i].flight);
    printf("Current booking: flight %d (%s -> %s) on %s %s, %d passenger(s).\n",
           t[i].flight, f[k].from, f[k].to, dayName(t[i].date), t[i].date, a);

    if (!pickDate(k, a, t[i].date, 0, d)) {
        printf("No changes made.\n");
        return;
    }

    keep = 1;                                      /* can everyone keep the same seat? */
    for (j = 0; j < a; j++)
        if (seatTaken(f[k].no, d, t[i].seat[j])) keep = 0;
    if (keep) {
        memcpy(newSeat, t[i].seat, sizeof(newSeat));
        printf("\nYour current seats are free on the new date and will be kept.\n");
    } else {
        printf("\nYour current seats are not free on the new date. Please choose new seats.\n");
        if (!chooseSeats(t[i].names, a, k, d, newSeat)) {
            printf("No changes made.\n");
            return;
        }
    }

    heading("RESCHEDULE SUMMARY");
    printf("Flight : %d (%s -> %s)\n", f[k].no, f[k].from, f[k].to);
    printf("Time   : ");
    printFlightTimes(k, "");
    printf("From   : %s %s\n", dayName(t[i].date), t[i].date);
    printf("To     : %s %s\n", dayName(d), d);
    printf("Seats  :");
    for (j = 0; j < a; j++) {
        seatName(newSeat[j], sn);
        printf(" %s", sn);
    }
    if (fee > 0) {
        printf("\nReschedule fee : Rs. %d (%d x Rs. %d, not refundable)\n", fee, a, RESCHEDULE_FEE);
        printf("Charged to     : %s\n", t[i].method);
    } else {
        printf("\nReschedule fee : Nil (same flight, same fare)\n");
    }

    if (!askYesNo("\nConfirm reschedule?")) {
        printf("No changes made. Your original booking is safe.\n");
        return;
    }

    strcpy(t[i].date, d);
    memcpy(t[i].seat, newSeat, sizeof(newSeat));
    if (fee > 0) chargeFee(i, fee);                /* module 4 records the payment */
    save();

    heading("TICKET RESCHEDULED");
    printTicket(i);
}

/* ==========================================================================
 *  MODULE 4 : PAYMENT AND REFUND SYSTEM
 *  - Payment at booking (UPI / card / net banking); the booking is confirmed
 *    only after the payment succeeds
 *  - Reschedule fees are charged to the original payment method
 *  - Refunds go back to the ORIGINAL payment method
 *  - Every payment, fee and refund is saved in a transaction log
 * ========================================================================== */

/* adds one record to the transaction log and returns its transaction ID */
const char *logTransaction(int ticketId, const char *type, int amount, const char *method) {
    struct Payment *p;
    if (np >= MAXP) return "N/A";                  /* log full (very unlikely) */
    p = &pay[np];
    memset(p, 0, sizeof(*p));
    p->ticketId = ticketId;
    snprintf(p->type, sizeof(p->type), "%s", type);
    p->amount = amount;
    snprintf(p->method, sizeof(p->method), "%s", method);
    snprintf(p->txn, sizeof(p->txn), "%.3s%06d", type, 100001 + np);   /* PAY100001 */
    nowText(p->time, sizeof(p->time));
    np++;
    return p->txn;
}

int validUpi(const char *s) {                      /* name@bank */
    const char *at = strchr(s, '@');
    int i, len = (int)strlen(s);
    if (at == NULL || strchr(at + 1, '@') != NULL) return 0;
    if (len > 30 || (int)(at - s) < 2 || len - (int)(at - s) - 1 < 2) return 0;
    for (i = 0; i < len; i++)
        if (!isalnum((unsigned char)s[i]) && s[i] != '@' && s[i] != '.' &&
            s[i] != '-' && s[i] != '_')
            return 0;
    return 1;
}

int validDigits4(const char *s) {                  /* exactly 4 digits */
    int i;
    if (strlen(s) != 4) return 0;
    for (i = 0; i < 4; i++)
        if (!isdigit((unsigned char)s[i])) return 0;
    return 1;
}

/* asks how the passenger wants to pay; fills method with a short description.
   Returns 1 if chosen, 0 if the passenger cancels the payment. */
int choosePaymentMethod(char *method, int size) {
    static const char *banks[4] = {"SBI", "HDFC Bank", "ICICI Bank", "Axis Bank"};
    int ch, b;
    char buf[100], line[60];

    boxTop("SELECT PAYMENT METHOD");
    boxLine("1. UPI");
    boxLine("2. Credit / Debit Card");
    boxLine("3. Net Banking");
    boxEnd();
    ch = askNumber("Enter your choice (0 to cancel payment): ", 1, 3, 1);
    if (ch == 0) return 0;

    if (ch == 1) {
        while (1) {
            printf("Enter your UPI ID (example: name@bank, 0 to cancel): ");
            readLine(buf, sizeof(buf));
            if (strcmp(buf, "0") == 0) return 0;
            if (validUpi(buf)) break;
            printf("That is not a valid UPI ID. Please try again.\n");
        }
        snprintf(method, size, "UPI (%.30s)", buf);
    } else if (ch == 2) {
        while (1) {
            printf("Enter the LAST 4 digits of your card (0 to cancel): ");
            readLine(buf, sizeof(buf));
            if (strcmp(buf, "0") == 0) return 0;
            if (validDigits4(buf)) break;
            printf("Please enter exactly 4 digits.\n");
        }
        snprintf(method, size, "Card ending %.4s", buf);
    } else {
        boxTop("SELECT YOUR BANK");
        for (b = 0; b < 4; b++) {
            snprintf(line, sizeof(line), "%d. %s", b + 1, banks[b]);
            boxLine(line);
        }
        boxEnd();
        b = askNumber("Enter your choice (0 to cancel payment): ", 1, 4, 1);
        if (b == 0) return 0;
        snprintf(method, size, "Net Banking (%s)", banks[b - 1]);
    }
    return 1;
}

/* pays `amount` for a new booking. Returns 1 on success (method filled in),
   0 if the passenger backs out - nothing is charged in that case. */
int makePayment(int ticketId, int amount, char *method, int size) {
    char q[100];
    const char *txn;

    heading("PAYMENT");
    printf("Amount to pay: Rs. %d\n", amount);
    if (!choosePaymentMethod(method, size)) return 0;

    snprintf(q, sizeof(q), "\nPay Rs. %d using %s?", amount, method);
    if (!askYesNo(q)) return 0;

    txn = logTransaction(ticketId, "PAYMENT", amount, method);
    heading("PAYMENT SUCCESSFUL");
    printf("Amount paid    : Rs. %d\n", amount);
    printf("Paid via       : %s\n", method);
    printf("Transaction ID : %s\n", txn);
    return 1;
}

/* reschedule fee: charged to the ticket's original payment method */
void chargeFee(int i, int amount) {
    const char *txn = logTransaction(t[i].id, "FEE", amount, t[i].method);
    t[i].paid += amount;
    t[i].fees += amount;                           /* fees are never refunded */
    heading("PAYMENT SUCCESSFUL");
    printf("Reschedule fee of Rs. %d charged to %s.\n", amount, t[i].method);
    printf("Transaction ID : %s\n", txn);
}

/* records a refund to the original payment method; returns its transaction ID */
const char *refundMoney(int i, int amount) {
    t[i].refund += amount;
    return logTransaction(t[i].id, "REFUND", amount, t[i].method);
}

void printRefundReceipt(int i, int amount, const char *txn) {
    heading("REFUND INITIATED");
    printf("Refund amount  : Rs. %d (after %d%% cancellation fee)\n", amount, CANCEL_FEE_PERCENT);
    printf("Refunded to    : %s\n", t[i].method);
    printf("Refund mode    : Original payment method\n");
    printf("Transaction ID : %s\n", txn);
    printf("Expected within: %s\n", REFUND_TIME);
}

void printTransactionHeader(void) {
    printf("Txn ID     Type     Amount      Date & time       Ticket\n");
    ruler('-', 58);
}

void printTransaction(const struct Payment *p) {
    printf("%-10s %-8s Rs.%-8d %-17s %d\n", p->txn, p->type, p->amount, p->time, p->ticketId);
    printf("           %s %s\n", p->type[0] == 'R' ? "to" : "via", p->method);
}

/* menu option: payment and refund history */
void paymentsMenu(void) {
    int ch, i, j;

    heading("PAYMENTS & REFUNDS");
    if (np == 0) { printf("No payments yet.\n"); return; }

    boxTop("PAYMENT OPTIONS");
    boxLine("1. Payments and refunds of one ticket");
    boxLine("2. All transactions");
    boxEnd();
    ch = askNumber("Enter your choice (0 to go back): ", 1, 2, 1);
    if (ch == 0) return;

    if (ch == 1) {
        i = askTicket();
        if (i == -1) return;
        printf("\nTicket %d | Paid via %s\n\n", t[i].id, t[i].method);
        printTransactionHeader();
        for (j = 0; j < np; j++)
            if (pay[j].ticketId == t[i].id) printTransaction(&pay[j]);
        printf("\nTotal paid (fare + fees)         : Rs. %d\n", t[i].paid);
        if (t[i].fees > 0)
            printf("Reschedule fees (not refundable) : Rs. %d\n", t[i].fees);
        printf("Total refunded                   : Rs. %d\n", t[i].refund);
        printf("Net amount paid                  : Rs. %d\n", t[i].paid - t[i].refund);
    } else {
        printf("\n");
        printTransactionHeader();
        for (j = 0; j < np; j++)
            printTransaction(&pay[j]);
    }
}

/* ================= Main ================= */
int main(void) {
    int ch;

    load();
    do {
        printf("\n---------- AIRLINE TICKET BOOKING SYSTEM ----------\n");
        printf("1. View Flights\n");
        printf("2. Book Ticket\n");
        printf("3. Search Ticket\n");
        printf("4. Cancel Ticket\n");
        printf("5. View All Bookings\n");
        printf("6. Payments & Refunds\n");
        printf("7. Exit\n");
        ch = askNumber("Enter your choice: ", 1, 7, 0);

        switch (ch) {
            case 1: viewFlights();     break;
            case 2: bookTicket();      break;
            case 3: searchTicket();    break;
            case 4: cancelTicket();    break;
            case 5: showAllBookings(); break;
            case 6: paymentsMenu();    break;
            case 7: save();
                    printf("Thank you for flying with us. Have a safe journey!\n");
                    break;
        }
    } while (ch != 7);
    return 0;
}
