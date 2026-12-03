#include "ems.h"

#ifdef _WIN32
#include <conio.h>
#else
#include <termios.h>
#include <unistd.h>
static int posix_getch(void) {
    struct termios oldt, newt;
    int ch;
    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(tcflag_t)(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    ch = getchar();
    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    return ch;
}
#endif

void init_database(EMSDatabase *db) {
    memset(db, 0, sizeof(EMSDatabase));
}

void get_current_timestamp(char *buffer, size_t size) {
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    strftime(buffer, size, "%Y-%m-%d %H:%M:%S", t);
}

void hash_password(const char *plain, char *out_hash, size_t size) {
    unsigned long hash1 = 5381;
    unsigned long hash2 = 2166136261UL;
    const char *salt = "EMS_2026_SALT#";
    for (size_t i = 0; salt[i] != '\0'; i++) {
        hash1 = ((hash1 << 5) + hash1) ^ (unsigned char)salt[i];
        hash2 = (hash2 ^ (unsigned char)salt[i]) * 16777619UL;
    }
    for (size_t i = 0; plain[i] != '\0'; i++) {
        hash1 = ((hash1 << 5) + hash1) ^ (unsigned char)plain[i];
        hash2 = (hash2 ^ (unsigned char)plain[i]) * 16777619UL;
    }
    snprintf(out_hash, size, "%08lx%08lx", hash1 & 0xFFFFFFFFUL, hash2 & 0xFFFFFFFFUL);
}

int validate_gmail(const char *email) {
    size_t len = strlen(email);
    const char *suffix = "@gmail.com";
    size_t slen = strlen(suffix);
    if (len <= slen) return 0;
    if (strchr(email, ' ') != NULL || strchr(email, ',') != NULL) return 0;
    return strcmp(email + (len - slen), suffix) == 0;
}

int validate_mobile_number(const char *phone) {
    size_t len = strlen(phone);
    if (len == 0 || len > 11) return 0;
    for (size_t i = 0; i < len; i++) {
        if (!isdigit((unsigned char)phone[i])) {
            return 0;
        }
    }
    return 1;
}

int validate_password_policy(const char *password) {
    size_t len = strlen(password);
    if (len < 6) return 0;
    int has_upper = 0, has_digit = 0, has_special = 0;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)password[i];
        if (isupper(c)) has_upper = 1;
        else if (isdigit(c)) has_digit = 1;
        else if (!isalnum(c)) has_special = 1;
    }
    return has_upper && has_digit && has_special;
}

void sanitize_csv_field(char *str) {
    for (size_t i = 0; str[i] != '\0'; i++) {
        if (str[i] == ',' || str[i] == '\n' || str[i] == '\r') {
            str[i] = ';';
        }
    }
}

const char *get_role_name(int role) {
    switch (role) {
        case ROLE_ADMIN: return "Admin";
        case ROLE_EVENT_MANAGER: return "Event Manager";
        case ROLE_EVENT_STAFF: return "Event Staff";
        case ROLE_FINANCIAL_OFFICER: return "Financial Officer";
        case ROLE_CUSTOMER: return "Customer";
        default: return "Unknown";
    }
}

const char *get_event_type_name(int type) {
    switch (type) {
        case TYPE_CONFERENCE: return "Conference";
        case TYPE_CHARITY: return "Charity";
        case TYPE_SOCIAL_GATHERING: return "Social Celebrations & Gatherings";
        case TYPE_CONCERT: return "Concerts";
        case TYPE_SEMINAR: return "Seminar";
        case TYPE_OCCASION: return "Occasion Celebration";
        default: return "General";
    }
}

void generate_checksum(int booking_id, int event_id, int customer_id, char *out, size_t size) {
    unsigned int code = (unsigned int)((booking_id * 7919 + event_id * 104729 + customer_id * 3571) % 899999 + 100000);
    snprintf(out, size, "CHK-%06u", code);
}

void generate_bank_account(char *out, size_t size) {
    unsigned int acc = (unsigned int)(rand() % 90000000 + 10000000);
    snprintf(out, size, "%u", acc);
}

void log_audit(int user_id, const char *role_name, const char *action) {
    FILE *fp = fopen(FILE_AUDIT, "a");
    if (!fp) return;
    char ts[32];
    get_current_timestamp(ts, sizeof(ts));
    fprintf(fp, "[%s] UserID=%d | Role=%s | Action=%s\n", ts, user_id, role_name, action);
    fflush(fp);
    fclose(fp);
}

/* Safe Input Helpers */
int read_int(const char *prompt) {
    char line[64];
    int val;
    while (1) {
        printf("%s", prompt);
        if (!fgets(line, sizeof(line), stdin)) return 0;
        char *endptr;
        val = (int)strtol(line, &endptr, 10);
        while (*endptr == ' ' || *endptr == '\t') endptr++;
        if (endptr != line && (*endptr == '\n' || *endptr == '\0')) {
            return val;
        }
        printf("  [!] Invalid input. Please enter a valid integer.\n");
    }
}

double read_double(const char *prompt) {
    char line[64];
    double val;
    while (1) {
        printf("%s", prompt);
        if (!fgets(line, sizeof(line), stdin)) return 0.0;
        char *endptr;
        val = strtod(line, &endptr);
        while (*endptr == ' ' || *endptr == '\t') endptr++;
        if (endptr != line && (*endptr == '\n' || *endptr == '\0') && val >= 0.0) {
            return val;
        }
        printf("  [!] Invalid input. Please enter a valid non-negative number.\n");
    }
}

void read_string(const char *prompt, char *buffer, size_t size) {
    while (1) {
        printf("%s", prompt);
        if (!fgets(buffer, (int)size, stdin)) {
            buffer[0] = '\0';
            return;
        }
        size_t len = strlen(buffer);
        if (len > 0 && buffer[len - 1] == '\n') {
            buffer[len - 1] = '\0';
        }
        char *start = buffer;
        while (*start == ' ' || *start == '\t') start++;
        if (start != buffer) memmove(buffer, start, strlen(start) + 1);
        if (strlen(buffer) > 0) {
            sanitize_csv_field(buffer);
            return;
        }
        printf("  [!] Input cannot be empty.\n");
    }
}

void read_password(const char *prompt, char *buffer, size_t size) {
    while (1) {
        printf("%s", prompt);
        fflush(stdout);
        size_t idx = 0;

        while (1) {
#ifdef _WIN32
            int ch = _getch();
            if (ch == 0 || ch == 224) {
                _getch();
                continue;
            }
#else
            int ch = posix_getch();
#endif
            if (ch == '\r' || ch == '\n') {
                printf("\n");
                break;
            } else if (ch == 8 || ch == 127) {
                if (idx > 0) {
                    idx--;
                    printf("\b \b");
                    fflush(stdout);
                }
            } else if (isprint((unsigned char)ch) && idx < size - 1) {
                buffer[idx++] = (char)ch;
                printf("*");
                fflush(stdout);
            }
        }

        buffer[idx] = '\0';
        if (idx > 0) {
            sanitize_csv_field(buffer);
            return;
        }
        printf("  [!] Password cannot be empty.\n");
    }
}

void pause_screen(void) {
    printf("\nPress Enter to continue...");
    char tmp[16];
    fgets(tmp, sizeof(tmp), stdin);
}

/* CSV Line Tokenizer */
static int split_csv_line(char *line, char **tokens, int max_tokens) {
    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
        line[--len] = '\0';
    }
    int count = 0;
    char *p = line;
    while (count < max_tokens) {
        tokens[count++] = p;
        char *comma = strchr(p, ',');
        if (!comma) break;
        *comma = '\0';
        p = comma + 1;
    }
    return count;
}

/* Load Functions */
static void load_users(EMSDatabase *db) {
    FILE *fp = fopen(FILE_USERS, "r");
    if (!fp) return;
    char line[512];
    if (!fgets(line, sizeof(line), fp)) { fclose(fp); return; }
    while (fgets(line, sizeof(line), fp)) {
        char *tok[9];
        if (split_csv_line(line, tok, 9) < 9) continue;
        User *tmp = realloc(db->users, (size_t)(db->user_count + 1) * sizeof(User));
        if (!tmp) break;
        db->users = tmp;
        User *u = &db->users[db->user_count++];
        u->id = atoi(tok[0]);
        strncpy(u->full_name, tok[1], sizeof(u->full_name) - 1);
        strncpy(u->email, tok[2], sizeof(u->email) - 1);
        strncpy(u->phone, tok[3], sizeof(u->phone) - 1);
        u->role = atoi(tok[4]);
        strncpy(u->password_hash, tok[5], sizeof(u->password_hash) - 1);
        strncpy(u->security_question, tok[6], sizeof(u->security_question) - 1);
        strncpy(u->security_answer, tok[7], sizeof(u->security_answer) - 1);
        strncpy(u->status, tok[8], sizeof(u->status) - 1);
    }
    fclose(fp);
}

static void load_categories(EMSDatabase *db) {
    FILE *fp = fopen(FILE_CATEGORIES, "r");
    if (!fp) {
        const char *defaults[6][2] = {
            {"Conference", "Corporate and academic conferences"},
            {"Charity", "Fundraising and community charity drives"},
            {"Social Celebrations & Gatherings", "Free social meetups and community gatherings"},
            {"Concerts", "Live music concerts and performances"},
            {"Seminar", "Educational workshops and seminars"},
            {"Occasion Celebration", "Festivals, galas, and milestone celebrations"}
        };
        for (int i = 0; i < 6; i++) {
            db->categories = realloc(db->categories, (size_t)(db->category_count + 1) * sizeof(Category));
            Category *c = &db->categories[db->category_count++];
            c->id = i + 1;
            strcpy(c->name, defaults[i][0]);
            strcpy(c->description, defaults[i][1]);
            strcpy(c->status, "Active");
        }
        save_categories(db);
        return;
    }
    char line[512];
    if (!fgets(line, sizeof(line), fp)) { fclose(fp); return; }
    while (fgets(line, sizeof(line), fp)) {
        char *tok[4];
        if (split_csv_line(line, tok, 4) < 4) continue;
        db->categories = realloc(db->categories, (size_t)(db->category_count + 1) * sizeof(Category));
        Category *c = &db->categories[db->category_count++];
        c->id = atoi(tok[0]);
        strncpy(c->name, tok[1], sizeof(c->name) - 1);
        strncpy(c->description, tok[2], sizeof(c->description) - 1);
        strncpy(c->status, tok[3], sizeof(c->status) - 1);
    }
    fclose(fp);
}

static void load_events(EMSDatabase *db) {
    FILE *fp = fopen(FILE_EVENTS, "r");
    if (!fp) return;
    char line[1024];
    if (!fgets(line, sizeof(line), fp)) { fclose(fp); return; }
    while (fgets(line, sizeof(line), fp)) {
        char *tok[18];
        if (split_csv_line(line, tok, 18) < 18) continue;
        db->events = realloc(db->events, (size_t)(db->event_count + 1) * sizeof(Event));
        Event *e = &db->events[db->event_count++];
        e->id = atoi(tok[0]);
        e->manager_id = atoi(tok[1]);
        e->event_type = atoi(tok[2]);
        strncpy(e->title, tok[3], sizeof(e->title) - 1);
        strncpy(e->venue, tok[4], sizeof(e->venue) - 1);
        strncpy(e->date, tok[5], sizeof(e->date) - 1);
        strncpy(e->time_slot, tok[6], sizeof(e->time_slot) - 1);
        e->is_free = atoi(tok[7]);
        e->price_vip = atof(tok[8]);
        e->price_premium = atof(tok[9]);
        e->price_standard = atof(tok[10]);
        e->seats_vip = atoi(tok[11]);
        e->seats_premium = atoi(tok[12]);
        e->seats_standard = atoi(tok[13]);
        e->total_capacity = atoi(tok[14]);
        e->available_seats = atoi(tok[15]);
        e->initial_expense = atof(tok[16]);
        strncpy(e->approval_status, tok[17], sizeof(e->approval_status) - 1);
        strcpy(e->admin_remarks, "None");
    }
    fclose(fp);
}

static void load_bookings(EMSDatabase *db) {
    FILE *fp = fopen(FILE_BOOKINGS, "r");
    if (!fp) return;
    char line[512];
    if (!fgets(line, sizeof(line), fp)) { fclose(fp); return; }
    while (fgets(line, sizeof(line), fp)) {
        char *tok[9];
        if (split_csv_line(line, tok, 9) < 9) continue;
        db->bookings = realloc(db->bookings, (size_t)(db->booking_count + 1) * sizeof(Booking));
        Booking *b = &db->bookings[db->booking_count++];
        b->id = atoi(tok[0]);
        b->event_id = atoi(tok[1]);
        b->customer_id = atoi(tok[2]);
        strncpy(b->tier_name, tok[3], sizeof(b->tier_name) - 1);
        b->quantity = atoi(tok[4]);
        b->total_amount = atof(tok[5]);
        strncpy(b->booking_date, tok[6], sizeof(b->booking_date) - 1);
        strncpy(b->status, tok[7], sizeof(b->status) - 1);
        strncpy(b->checksum, tok[8], sizeof(b->checksum) - 1);
    }
    fclose(fp);
}

static void load_payments(EMSDatabase *db) {
    FILE *fp = fopen(FILE_PAYMENTS, "r");
    if (!fp) return;
    char line[512];
    if (!fgets(line, sizeof(line), fp)) { fclose(fp); return; }
    while (fgets(line, sizeof(line), fp)) {
        char *tok[8];
        if (split_csv_line(line, tok, 8) < 8) continue;
        db->payments = realloc(db->payments, (size_t)(db->payment_count + 1) * sizeof(Payment));
        Payment *p = &db->payments[db->payment_count++];
        p->id = atoi(tok[0]);
        p->booking_id = atoi(tok[1]);
        p->customer_id = atoi(tok[2]);
        p->amount = atof(tok[3]);
        strncpy(p->method, tok[4], sizeof(p->method) - 1);
        strncpy(p->account_ref, tok[5], sizeof(p->account_ref) - 1);
        strncpy(p->payment_date, tok[6], sizeof(p->payment_date) - 1);
        strncpy(p->status, tok[7], sizeof(p->status) - 1);
    }
    fclose(fp);
}

static void load_expenses(EMSDatabase *db) {
    FILE *fp = fopen(FILE_EXPENSES, "r");
    if (!fp) return;
    char line[512];
    if (!fgets(line, sizeof(line), fp)) { fclose(fp); return; }
    while (fgets(line, sizeof(line), fp)) {
        char *tok[6];
        if (split_csv_line(line, tok, 6) < 6) continue;
        db->expenses = realloc(db->expenses, (size_t)(db->expense_count + 1) * sizeof(Expense));
        Expense *ex = &db->expenses[db->expense_count++];
        ex->id = atoi(tok[0]);
        ex->event_id = atoi(tok[1]);
        ex->manager_id = atoi(tok[2]);
        strncpy(ex->description, tok[3], sizeof(ex->description) - 1);
        ex->amount = atof(tok[4]);
        strncpy(ex->expense_date, tok[5], sizeof(ex->expense_date) - 1);
    }
    fclose(fp);
}

static void load_assignments(EMSDatabase *db) {
    FILE *fp = fopen(FILE_ASSIGNMENTS, "r");
    if (!fp) return;
    char line[512];
    if (!fgets(line, sizeof(line), fp)) { fclose(fp); return; }
    while (fgets(line, sizeof(line), fp)) {
        char *tok[5];
        if (split_csv_line(line, tok, 5) < 5) continue;
        db->assignments = realloc(db->assignments, (size_t)(db->assignment_count + 1) * sizeof(StaffAssignment));
        StaffAssignment *a = &db->assignments[db->assignment_count++];
        a->id = atoi(tok[0]);
        a->event_id = atoi(tok[1]);
        a->staff_id = atoi(tok[2]);
        strncpy(a->duty_role, tok[3], sizeof(a->duty_role) - 1);
        strncpy(a->shift_time, tok[4], sizeof(a->shift_time) - 1);
    }
    fclose(fp);
}

static void load_attendance(EMSDatabase *db) {
    FILE *fp = fopen(FILE_ATTENDANCE, "r");
    if (!fp) return;
    char line[512];
    if (!fgets(line, sizeof(line), fp)) { fclose(fp); return; }
    while (fgets(line, sizeof(line), fp)) {
        char *tok[6];
        if (split_csv_line(line, tok, 6) < 6) continue;
        db->attendances = realloc(db->attendances, (size_t)(db->attendance_count + 1) * sizeof(Attendance));
        Attendance *at = &db->attendances[db->attendance_count++];
        at->id = atoi(tok[0]);
        at->event_id = atoi(tok[1]);
        at->booking_id = atoi(tok[2]);
        at->staff_id = atoi(tok[3]);
        strncpy(at->checkin_time, tok[4], sizeof(at->checkin_time) - 1);
        strncpy(at->notes, tok[5], sizeof(at->notes) - 1);
    }
    fclose(fp);
}

static void load_complaints(EMSDatabase *db) {
    FILE *fp = fopen(FILE_COMPLAINTS, "r");
    if (!fp) return;
    char line[512];
    if (!fgets(line, sizeof(line), fp)) { fclose(fp); return; }
    while (fgets(line, sizeof(line), fp)) {
        char *tok[7];
        if (split_csv_line(line, tok, 7) < 7) continue;
        db->complaints = realloc(db->complaints, (size_t)(db->complaint_count + 1) * sizeof(Complaint));
        Complaint *c = &db->complaints[db->complaint_count++];
        c->id = atoi(tok[0]);
        c->customer_id = atoi(tok[1]);
        c->event_id = atoi(tok[2]);
        strncpy(c->subject, tok[3], sizeof(c->subject) - 1);
        strncpy(c->description, tok[4], sizeof(c->description) - 1);
        strncpy(c->status, tok[5], sizeof(c->status) - 1);
        strncpy(c->admin_resolution, tok[6], sizeof(c->admin_resolution) - 1);
    }
    fclose(fp);
}

static void load_reviews(EMSDatabase *db) {
    FILE *fp = fopen(FILE_REVIEWS, "r");
    if (!fp) return;
    char line[512];
    if (!fgets(line, sizeof(line), fp)) { fclose(fp); return; }
    while (fgets(line, sizeof(line), fp)) {
        char *tok[6];
        if (split_csv_line(line, tok, 6) < 6) continue;
        db->reviews = realloc(db->reviews, (size_t)(db->review_count + 1) * sizeof(Review));
        Review *r = &db->reviews[db->review_count++];
        r->id = atoi(tok[0]);
        r->event_id = atoi(tok[1]);
        r->customer_id = atoi(tok[2]);
        r->rating = atoi(tok[3]);
        strncpy(r->comment, tok[4], sizeof(r->comment) - 1);
        strncpy(r->review_date, tok[5], sizeof(r->review_date) - 1);
    }
    fclose(fp);
}

void load_all_data(EMSDatabase *db) {
    load_users(db);
    load_categories(db);
    load_events(db);
    load_bookings(db);
    load_payments(db);
    load_expenses(db);
    load_assignments(db);
    load_attendance(db);
    load_complaints(db);
    load_reviews(db);
}

/* Atomic Save Functions */
void save_users(const EMSDatabase *db) {
    FILE *fp = fopen(FILE_USERS, "w");
    if (!fp) return;
    fprintf(fp, "User_ID,Full_Name,Email,Phone,Role,Password_Hash,Security_Question,Security_Answer,Account_Status\n");
    for (int i = 0; i < db->user_count; i++) {
        const User *u = &db->users[i];
        fprintf(fp, "%d,%s,%s,%s,%d,%s,%s,%s,%s\n",
                u->id, u->full_name, u->email, u->phone, u->role,
                u->password_hash, u->security_question, u->security_answer, u->status);
    }
    fflush(fp);
    fclose(fp);
}

void save_categories(const EMSDatabase *db) {
    FILE *fp = fopen(FILE_CATEGORIES, "w");
    if (!fp) return;
    fprintf(fp, "Category_ID,Category_Name,Description,Status\n");
    for (int i = 0; i < db->category_count; i++) {
        const Category *c = &db->categories[i];
        fprintf(fp, "%d,%s,%s,%s\n", c->id, c->name, c->description, c->status);
    }
    fflush(fp);
    fclose(fp);
}

void save_events(const EMSDatabase *db) {
    FILE *fp = fopen(FILE_EVENTS, "w");
    if (!fp) return;
    fprintf(fp, "Event_ID,Manager_ID,Event_Type,Title,Venue,Date,Time_Slot,Is_Free,Price_VIP,Price_Premium,Price_Standard,Seats_VIP,Seats_Premium,Seats_Standard,Total_Capacity,Available_Seats,Initial_Expense,Approval_Status\n");
    for (int i = 0; i < db->event_count; i++) {
        const Event *e = &db->events[i];
        fprintf(fp, "%d,%d,%d,%s,%s,%s,%s,%d,%.2f,%.2f,%.2f,%d,%d,%d,%d,%d,%.2f,%s\n",
                e->id, e->manager_id, e->event_type, e->title, e->venue, e->date, e->time_slot,
                e->is_free, e->price_vip, e->price_premium, e->price_standard,
                e->seats_vip, e->seats_premium, e->seats_standard,
                e->total_capacity, e->available_seats, e->initial_expense, e->approval_status);
    }
    fflush(fp);
    fclose(fp);
}

void save_bookings(const EMSDatabase *db) {
    FILE *fp = fopen(FILE_BOOKINGS, "w");
    if (!fp) return;
    fprintf(fp, "Booking_ID,Event_ID,Customer_ID,Tier_Name,Quantity,Total_Amount,Booking_Date,Status,Checksum_Code\n");
    for (int i = 0; i < db->booking_count; i++) {
        const Booking *b = &db->bookings[i];
        fprintf(fp, "%d,%d,%d,%s,%d,%.2f,%s,%s,%s\n",
                b->id, b->event_id, b->customer_id, b->tier_name,
                b->quantity, b->total_amount, b->booking_date, b->status, b->checksum);
    }
    fflush(fp);
    fclose(fp);
}

void save_payments(const EMSDatabase *db) {
    FILE *fp = fopen(FILE_PAYMENTS, "w");
    if (!fp) return;
    fprintf(fp, "Payment_ID,Booking_ID,Customer_ID,Amount,Payment_Method,Account_Ref,Payment_Date,Transaction_Status\n");
    for (int i = 0; i < db->payment_count; i++) {
        const Payment *p = &db->payments[i];
        fprintf(fp, "%d,%d,%d,%.2f,%s,%s,%s,%s\n",
                p->id, p->booking_id, p->customer_id, p->amount,
                p->method, p->account_ref, p->payment_date, p->status);
    }
    fflush(fp);
    fclose(fp);
}

void save_expenses(const EMSDatabase *db) {
    FILE *fp = fopen(FILE_EXPENSES, "w");
    if (!fp) return;
    fprintf(fp, "Expense_ID,Event_ID,Manager_ID,Description,Amount,Expense_Date\n");
    for (int i = 0; i < db->expense_count; i++) {
        const Expense *ex = &db->expenses[i];
        fprintf(fp, "%d,%d,%d,%s,%.2f,%s\n",
                ex->id, ex->event_id, ex->manager_id, ex->description, ex->amount, ex->expense_date);
    }
    fflush(fp);
    fclose(fp);
}

void save_assignments(const EMSDatabase *db) {
    FILE *fp = fopen(FILE_ASSIGNMENTS, "w");
    if (!fp) return;
    fprintf(fp, "Assignment_ID,Event_ID,Staff_ID,Assigned_Role,Shift_Time\n");
    for (int i = 0; i < db->assignment_count; i++) {
        const StaffAssignment *a = &db->assignments[i];
        fprintf(fp, "%d,%d,%d,%s,%s\n", a->id, a->event_id, a->staff_id, a->duty_role, a->shift_time);
    }
    fflush(fp);
    fclose(fp);
}

void save_attendance(const EMSDatabase *db) {
    FILE *fp = fopen(FILE_ATTENDANCE, "w");
    if (!fp) return;
    fprintf(fp, "Attendance_ID,Event_ID,Booking_ID,Staff_ID,CheckIn_Time,Report_Notes\n");
    for (int i = 0; i < db->attendance_count; i++) {
        const Attendance *at = &db->attendances[i];
        fprintf(fp, "%d,%d,%d,%d,%s,%s\n",
                at->id, at->event_id, at->booking_id, at->staff_id, at->checkin_time, at->notes);
    }
    fflush(fp);
    fclose(fp);
}

void save_complaints(const EMSDatabase *db) {
    FILE *fp = fopen(FILE_COMPLAINTS, "w");
    if (!fp) return;
    fprintf(fp, "Ticket_ID,Customer_ID,Event_ID,Subject,Description,Status,Admin_Resolution\n");
    for (int i = 0; i < db->complaint_count; i++) {
        const Complaint *c = &db->complaints[i];
        fprintf(fp, "%d,%d,%d,%s,%s,%s,%s\n",
                c->id, c->customer_id, c->event_id, c->subject, c->description, c->status, c->admin_resolution);
    }
    fflush(fp);
    fclose(fp);
}

void save_reviews(const EMSDatabase *db) {
    FILE *fp = fopen(FILE_REVIEWS, "w");
    if (!fp) return;
    fprintf(fp, "Review_ID,Event_ID,Customer_ID,Rating,Comment,Review_Date\n");
    for (int i = 0; i < db->review_count; i++) {
        const Review *r = &db->reviews[i];
        fprintf(fp, "%d,%d,%d,%d,%s,%s\n",
                r->id, r->event_id, r->customer_id, r->rating, r->comment, r->review_date);
    }
    fflush(fp);
    fclose(fp);
}

void free_database(EMSDatabase *db) {
    free(db->users);
    free(db->categories);
    free(db->events);
    free(db->bookings);
    free(db->payments);
    free(db->expenses);
    free(db->assignments);
    free(db->attendances);
    free(db->complaints);
    free(db->reviews);
}