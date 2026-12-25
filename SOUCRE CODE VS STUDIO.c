/*
 * PARKING LOT MANAGEMENT SYSTEM
 * Concepts: structures, enumerated types, unions, arrays of structures,
 *           functions, pointers, binary file handling
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define DATA_FILE    "parking.dat"
#define TOTAL_SLOTS  12
#define REG_LEN      15
#define UPI_LEN      30
#define LINE_LEN     100

/* ---------------------- enumerated types ---------------------- */
typedef enum { TWO_WHEELER, CAR, TRUCK, TYPE_COUNT } VehicleType;
typedef enum { FREE, OCCUPIED } SlotStatus;
typedef enum { CASH, CARD, UPI } PaymentMode;
typedef enum { M_PARK = 1, M_EXIT, M_STATUS, M_SEARCH, M_REPORT, M_QUIT } MenuChoice;

/* names and hourly rates, indexed by the enum value */
static const char *TYPE_NAME[TYPE_COUNT] = { "TWO WHEELER", "CAR", "TRUCK" };
static const int   RATE_PER_HOUR[TYPE_COUNT] = { 10, 30, 60 };

/* ---------------------- structures and unions ----------------- */
typedef struct {
    int hour;
    int minute;
} Time;

/* only ONE member is used, chosen by Vehicle.type */
typedef union {
    int   helmets;      /* used for TWO_WHEELER */
    int   seats;        /* used for CAR         */
    float loadTons;     /* used for TRUCK       */
} ExtraInfo;

typedef struct {
    char        regNo[REG_LEN];
    VehicleType type;           /* tag: tells which union member is valid */
    ExtraInfo   extra;
    Time        entry;
} Vehicle;

typedef struct {
    int         number;
    VehicleType zone;           /* only this type of vehicle may park here */
    SlotStatus  status;
    Vehicle     vehicle;        /* valid only when status is OCCUPIED */
} Slot;

/* only ONE member is used, chosen by Payment.mode */
typedef union {
    int  cashGiven;
    char cardLast4[5];
    char upiId[UPI_LEN];
} PaymentInfo;

typedef struct {
    PaymentMode mode;           /* tag for the union */
    PaymentInfo info;
} Payment;

typedef struct {
    Slot slots[TOTAL_SLOTS];
    int  vehiclesServed[TYPE_COUNT];
    int  revenue[TYPE_COUNT];
} ParkingLot;

/* ---------------------- function prototypes ------------------- */
void  readLine(const char *prompt, char *buf, int size);
int   readInt(const char *prompt, int min, int max);
Time  readTime(const char *prompt);
void  readReg(char *reg);
int   toMinutes(Time t);
int   calculateFee(VehicleType type, int minutes);
void  initLot(ParkingLot *lot);
void  saveLot(const ParkingLot *lot);
int   loadLot(ParkingLot *lot);
Slot *findFreeSlot(ParkingLot *lot, VehicleType type);
Slot *findSlotByReg(ParkingLot *lot, const char *reg);
void  describeExtra(const Vehicle *v, char *out, int size);
void  collectPayment(Payment *p, int fee);
void  printReceipt(const Slot *s, Time out, int minutes, int fee, const Payment *p);
void  parkVehicle(ParkingLot *lot);
void  exitVehicle(ParkingLot *lot);
void  showStatus(const ParkingLot *lot);
void  searchVehicle(ParkingLot *lot);
void  showReport(const ParkingLot *lot);

/* ---------------------- input functions ----------------------- */
void readLine(const char *prompt, char *buf, int size)
{
    printf("%s", prompt);
    if (fgets(buf, size, stdin) == NULL) {      /* end of input */
        printf("\n");
        exit(0);
    }
    buf[strcspn(buf, "\n")] = '\0';
}

int readInt(const char *prompt, int min, int max)
{
    char line[LINE_LEN], extra;
    int v;
    for (;;) {
        readLine(prompt, line, sizeof line);
        if (sscanf(line, "%d %c", &v, &extra) == 1 && v >= min && v <= max)
            return v;
        printf("INVALID INPUT. ENTER A NUMBER FROM %d TO %d.\n", min, max);
    }
}

Time readTime(const char *prompt)
{
    char line[LINE_LEN], extra;
    Time t;
    for (;;) {
        readLine(prompt, line, sizeof line);
        if (sscanf(line, "%d:%d %c", &t.hour, &t.minute, &extra) == 2 &&
            t.hour >= 0 && t.hour <= 23 && t.minute >= 0 && t.minute <= 59)
            return t;
        printf("INVALID TIME. USE HH:MM IN 24 HOUR FORMAT (EXAMPLE 09:30).\n");
    }
}

void readReg(char *reg)
{
    char line[LINE_LEN];
    int i, ok;
    for (;;) {
        readLine("ENTER REGISTRATION NUMBER : ", line, sizeof line);
        ok = (strlen(line) >= 4 && strlen(line) < REG_LEN);
        for (i = 0; ok && line[i] != '\0'; i++)
            if (!isalnum((unsigned char)line[i]))
                ok = 0;
        if (ok) {
            for (i = 0; line[i] != '\0'; i++)
                reg[i] = (char)toupper((unsigned char)line[i]);
            reg[i] = '\0';
            return;
        }
        printf("INVALID NUMBER. USE 4 TO %d LETTERS OR DIGITS, NO SPACES.\n", REG_LEN - 1);
    }
}

/* ---------------------- time and fee -------------------------- */
int toMinutes(Time t)
{
    return t.hour * 60 + t.minute;
}

/* every started hour is billed; minimum one hour */
int calculateFee(VehicleType type, int minutes)
{
    int hours = (minutes + 59) / 60;
    if (hours < 1)
        hours = 1;
    return hours * RATE_PER_HOUR[type];
}

/* ---------------------- lot set-up and file ------------------- */
void initLot(ParkingLot *lot)
{
    int i;
    memset(lot, 0, sizeof(ParkingLot));
    for (i = 0; i < TOTAL_SLOTS; i++) {
        lot->slots[i].number = i + 1;
        lot->slots[i].status = FREE;
        if (i < 4)       lot->slots[i].zone = TWO_WHEELER;   /* slots 1-4   */
        else if (i < 10) lot->slots[i].zone = CAR;           /* slots 5-10  */
        else             lot->slots[i].zone = TRUCK;         /* slots 11-12 */
    }
}

void saveLot(const ParkingLot *lot)
{
    FILE *fp = fopen(DATA_FILE, "wb");
    if (fp == NULL) {
        printf("WARNING: CANNOT SAVE DATA.\n");
        return;
    }
    fwrite(lot, sizeof(ParkingLot), 1, fp);
    fclose(fp);
}

int loadLot(ParkingLot *lot)
{
    FILE *fp = fopen(DATA_FILE, "rb");
    int ok;
    if (fp == NULL)
        return 0;                                /* first run: no file yet */
    ok = (fread(lot, sizeof(ParkingLot), 1, fp) == 1);
    fclose(fp);
    return ok;
}

/* ---------------------- searching ----------------------------- */
Slot *findFreeSlot(ParkingLot *lot, VehicleType type)
{
    int i;
    for (i = 0; i < TOTAL_SLOTS; i++)
        if (lot->slots[i].zone == type && lot->slots[i].status == FREE)
            return &lot->slots[i];
    return NULL;
}

Slot *findSlotByReg(ParkingLot *lot, const char *reg)
{
    int i;
    for (i = 0; i < TOTAL_SLOTS; i++)
        if (lot->slots[i].status == OCCUPIED &&
            strcmp(lot->slots[i].vehicle.regNo, reg) == 0)
            return &lot->slots[i];
    return NULL;
}

/* reads the union member that matches the vehicle type */
void describeExtra(const Vehicle *v, char *out, int size)
{
    switch (v->type) {
    case TWO_WHEELER: snprintf(out, size, "HELMETS: %d", v->extra.helmets); break;
    case CAR:         snprintf(out, size, "SEATS: %d", v->extra.seats); break;
    case TRUCK:       snprintf(out, size, "LOAD: %.1f TONS", v->extra.loadTons); break;
    default:          snprintf(out, size, "-");
    }
}

/* ---------------------- payment ------------------------------- */
void collectPayment(Payment *p, int fee)
{
    char line[LINE_LEN];
    int i, ok, mode;

    printf("PAYMENT MODE: 1. CASH  2. CARD  3. UPI\n");
    mode = readInt("CHOOSE PAYMENT MODE : ", 1, 3);
    p->mode = (PaymentMode)(mode - 1);

    switch (p->mode) {
    case CASH:
        do {
            p->info.cashGiven = readInt("CASH RECEIVED (RS.) : ", 0, 100000);
            if (p->info.cashGiven < fee)
                printf("AMOUNT IS LESS THAN THE FEE OF RS.%d.\n", fee);
        } while (p->info.cashGiven < fee);
        break;
    case CARD:
        for (;;) {
            readLine("LAST 4 DIGITS OF CARD : ", line, sizeof line);
            ok = (strlen(line) == 4);
            for (i = 0; ok && i < 4; i++)
                if (!isdigit((unsigned char)line[i]))
                    ok = 0;
            if (ok) {
                strcpy(p->info.cardLast4, line);
                break;
            }
            printf("ENTER EXACTLY 4 DIGITS.\n");
        }
        break;
    case UPI:
        for (;;) {
            readLine("UPI ID (NAME@BANK) : ", line, sizeof line);
            if (strlen(line) > 3 && strlen(line) < UPI_LEN &&
                strchr(line, '@') != NULL && strchr(line, ' ') == NULL) {
                for (i = 0; line[i] != '\0'; i++)
                    p->info.upiId[i] = (char)toupper((unsigned char)line[i]);
                p->info.upiId[i] = '\0';
                break;
            }
            printf("INVALID UPI ID.\n");
        }
        break;
    default:
        break;
    }
}

void printReceipt(const Slot *s, Time out, int minutes, int fee, const Payment *p)
{
    printf("\n------------ PARKING RECEIPT ------------\n");
    printf("SLOT NUMBER  : %d\n", s->number);
    printf("VEHICLE NO.  : %s\n", s->vehicle.regNo);
    printf("VEHICLE TYPE : %s\n", TYPE_NAME[s->vehicle.type]);
    printf("ENTRY TIME   : %02d:%02d\n", s->vehicle.entry.hour, s->vehicle.entry.minute);
    printf("EXIT TIME    : %02d:%02d\n", out.hour, out.minute);
    printf("DURATION     : %d H %d MIN\n", minutes / 60, minutes % 60);
    printf("RATE         : RS.%d PER HOUR\n", RATE_PER_HOUR[s->vehicle.type]);
    printf("TOTAL FEE    : RS.%d\n", fee);
    switch (p->mode) {
    case CASH:
        printf("PAYMENT      : CASH, CHANGE RS.%d\n", p->info.cashGiven - fee);
        break;
    case CARD:
        printf("PAYMENT      : CARD ENDING %s\n", p->info.cardLast4);
        break;
    case UPI:
        printf("PAYMENT      : UPI (%s)\n", p->info.upiId);
        break;
    default:
        break;
    }
    printf("-----------------------------------------\n");
}

/* ---------------------- main operations ----------------------- */
void parkVehicle(ParkingLot *lot)
{
    Vehicle v;
    Slot *s;
    char reg[REG_LEN];
    int choice;

    memset(&v, 0, sizeof v);
    readReg(reg);
    if (findSlotByReg(lot, reg) != NULL) {
        printf("ERROR: VEHICLE %s IS ALREADY PARKED.\n", reg);
        return;
    }
    strcpy(v.regNo, reg);

    printf("VEHICLE TYPE: 1. TWO WHEELER  2. CAR  3. TRUCK\n");
    choice = readInt("CHOOSE VEHICLE TYPE : ", 1, 3);
    v.type = (VehicleType)(choice - 1);

    /* fill only the union member that belongs to this type */
    switch (v.type) {
    case TWO_WHEELER:
        v.extra.helmets = readInt("NUMBER OF HELMETS (0-2) : ", 0, 2);
        break;
    case CAR:
        v.extra.seats = readInt("NUMBER OF SEATS (2-8) : ", 2, 8);
        break;
    case TRUCK:
        v.extra.loadTons = (float)readInt("LOAD IN TONS (1-40) : ", 1, 40);
        break;
    default:
        break;
    }
    v.entry = readTime("ENTRY TIME (HH:MM) : ");

    s = findFreeSlot(lot, v.type);
    if (s == NULL) {
        printf("SORRY, NO FREE SLOT FOR A %s.\n", TYPE_NAME[v.type]);
        return;
    }
    s->vehicle = v;
    s->status = OCCUPIED;
    printf("VEHICLE %s PARKED IN SLOT %d.\n", v.regNo, s->number);
    saveLot(lot);
}

void exitVehicle(ParkingLot *lot)
{
    char reg[REG_LEN];
    Slot *s;
    Payment pay;
    Time out;
    int minutes, fee;

    readReg(reg);
    s = findSlotByReg(lot, reg);
    if (s == NULL) {
        printf("VEHICLE %s IS NOT IN THE PARKING LOT.\n", reg);
        return;
    }
    out = readTime("EXIT TIME (HH:MM) : ");
    if (toMinutes(out) < toMinutes(s->vehicle.entry)) {
        printf("ERROR: EXIT TIME IS EARLIER THAN ENTRY TIME (%02d:%02d).\n",
               s->vehicle.entry.hour, s->vehicle.entry.minute);
        return;
    }
    minutes = toMinutes(out) - toMinutes(s->vehicle.entry);
    fee = calculateFee(s->vehicle.type, minutes);

    memset(&pay, 0, sizeof pay);
    collectPayment(&pay, fee);
    printReceipt(s, out, minutes, fee, &pay);

    lot->vehiclesServed[s->vehicle.type]++;
    lot->revenue[s->vehicle.type] += fee;
    memset(&s->vehicle, 0, sizeof(Vehicle));
    s->status = FREE;
    saveLot(lot);
}

void showStatus(const ParkingLot *lot)
{
    int i, freeCount[TYPE_COUNT] = { 0 };
    char details[40];
    const Slot *s;

    printf("\nSLOT  ZONE         STATUS    VEHICLE      DETAILS          ENTRY\n");
    printf("--------------------------------------------------------------------\n");
    for (i = 0; i < TOTAL_SLOTS; i++) {
        s = &lot->slots[i];
        if (s->status == FREE) {
            printf("%-6d%-13s%-10s%-13s%-17s%s\n", s->number,
                   TYPE_NAME[s->zone], "FREE", "-", "-", "-");
            freeCount[s->zone]++;
        } else {
            describeExtra(&s->vehicle, details, sizeof details);
            printf("%-6d%-13s%-10s%-13s%-17s%02d:%02d\n", s->number,
                   TYPE_NAME[s->zone], "OCCUPIED", s->vehicle.regNo, details,
                   s->vehicle.entry.hour, s->vehicle.entry.minute);
        }
    }
    printf("--------------------------------------------------------------------\n");
    printf("FREE SLOTS -> ");
    for (i = 0; i < TYPE_COUNT; i++)
        printf("%s: %d%s", TYPE_NAME[i], freeCount[i], i < TYPE_COUNT - 1 ? "   " : "\n");
}

void searchVehicle(ParkingLot *lot)
{
    char reg[REG_LEN], details[40];
    Slot *s;

    readReg(reg);
    s = findSlotByReg(lot, reg);
    if (s == NULL) {
        printf("VEHICLE %s IS NOT IN THE PARKING LOT.\n", reg);
        return;
    }
    describeExtra(&s->vehicle, details, sizeof details);
    printf("\nVEHICLE %s FOUND.\n", s->vehicle.regNo);
    printf("SLOT    : %d\n", s->number);
    printf("TYPE    : %s\n", TYPE_NAME[s->vehicle.type]);
    printf("DETAILS : %s\n", details);
    printf("ENTRY   : %02d:%02d\n", s->vehicle.entry.hour, s->vehicle.entry.minute);
}

void showReport(const ParkingLot *lot)
{
    int i, served = 0, total = 0, parked = 0;

    for (i = 0; i < TOTAL_SLOTS; i++)
        if (lot->slots[i].status == OCCUPIED)
            parked++;

    printf("\n------------ DAILY REPORT ------------\n");
    printf("%-14s%-10s%s\n", "VEHICLE TYPE", "SERVED", "REVENUE (RS.)");
    for (i = 0; i < TYPE_COUNT; i++) {
        printf("%-14s%-10d%d\n", TYPE_NAME[i], lot->vehiclesServed[i], lot->revenue[i]);
        served += lot->vehiclesServed[i];
        total += lot->revenue[i];
    }
    printf("--------------------------------------\n");
    printf("%-14s%-10d%d\n", "TOTAL", served, total);
    printf("CURRENTLY PARKED : %d OF %d SLOTS\n", parked, TOTAL_SLOTS);
}

/* ---------------------- main ---------------------------------- */
int main(void)
{
    ParkingLot lot;
    int choice;

    if (loadLot(&lot))
        printf("PREVIOUS RECORDS LOADED.\n");
    else {
        initLot(&lot);
        printf("NEW PARKING LOT CREATED WITH %d SLOTS.\n", TOTAL_SLOTS);
    }

    do {
        printf("\n===== PARKING LOT MANAGEMENT SYSTEM =====\n");
        printf("1. PARK A VEHICLE\n");
        printf("2. VEHICLE EXIT AND BILLING\n");
        printf("3. SHOW SLOT STATUS\n");
        printf("4. SEARCH A VEHICLE\n");
        printf("5. DAILY REPORT\n");
        printf("6. EXIT\n");
        choice = readInt("ENTER YOUR CHOICE : ", 0, 1000);

        switch ((MenuChoice)choice) {
        case M_PARK:   parkVehicle(&lot);   break;
        case M_EXIT:   exitVehicle(&lot);   break;
        case M_STATUS: showStatus(&lot);    break;
        case M_SEARCH: searchVehicle(&lot); break;
        case M_REPORT: showReport(&lot);    break;
        case M_QUIT:   printf("THANK YOU. DATA SAVED.\n"); break;
        default:       printf("INVALID CHOICE. TRY AGAIN.\n");
        }
    } while (choice != M_QUIT);

    saveLot(&lot);
    return 0;
}
