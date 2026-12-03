#ifndef EMS_H
#define EMS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

/* File Paths */
#define FILE_USERS        "users.csv"
#define FILE_CATEGORIES   "categories.csv"
#define FILE_EVENTS       "events.csv"
#define FILE_BOOKINGS     "bookings.csv"
#define FILE_PAYMENTS     "payments.csv"
#define FILE_EXPENSES     "expenses.csv"
#define FILE_ASSIGNMENTS  "staff_assignments.csv"
#define FILE_ATTENDANCE   "attendance.csv"
#define FILE_COMPLAINTS   "complaints.csv"
#define FILE_REVIEWS      "reviews.csv"
#define FILE_AUDIT        "audit_log.txt"

/* Role Constants */
#define ROLE_ADMIN             1
#define ROLE_EVENT_MANAGER     2
#define ROLE_EVENT_STAFF       3
#define ROLE_FINANCIAL_OFFICER 4
#define ROLE_CUSTOMER          5

/* Event Types */
#define TYPE_CONFERENCE        1
#define TYPE_CHARITY           2
#define TYPE_SOCIAL_GATHERING  3 /* Free / No Tickets */
#define TYPE_CONCERT           4
#define TYPE_SEMINAR           5
#define TYPE_OCCASION          6

/* Data Structures */
typedef struct {
    int id;
    char full_name[64];
    char email[64];
    char phone[24];
    int role;
    char password_hash[64];
    char security_question[128];
    char security_answer[64];
    char status[16]; /* Active / Pending / Rejected */
} User;

typedef struct {
    int id;
    char name[48];
    char description[128];
    char status[16]; /* Active / Inactive */
} Category;

typedef struct {
    int id;
    int manager_id;
    int event_type;
    char title[80];
    char venue[80];
    char date[20];      /* YYYY-MM-DD */
    char time_slot[24]; /* e.g., 10:00 AM - 02:00 PM */
    int is_free;        /* 1 = Social Celebrations & Gatherings (Free), 0 = Paid */
    double price_vip;
    double price_premium;
    double price_standard;
    int seats_vip;
    int seats_premium;
    int seats_standard;
    int total_capacity;
    int available_seats;
    double initial_expense;
    char approval_status[20]; /* Pending / Approved / Rejected / Cancelled */
    char admin_remarks[128];
} Event;

typedef struct {
    int id;
    int event_id;
    int customer_id;
    char tier_name[24]; /* Free / VIP / Premium / Standard */
    int quantity;
    double total_amount;
    char booking_date[24];
    char status[20]; /* Confirmed / CheckedIn / Cancelled / Refunded */
    char checksum[16];
} Booking;

typedef struct {
    int id;
    int booking_id;
    int customer_id;
    double amount;
    char method[32]; /* Free / Mobile Banking / Bank Payment */
    char account_ref[32];
    char payment_date[24];
    char status[20]; /* Paid / RefundPending / Refunded */
} Payment;

typedef struct {
    int id;
    int event_id;
    int manager_id;
    char description[100];
    double amount;
    char expense_date[24];
} Expense;

typedef struct {
    int id;
    int event_id;
    int staff_id;
    char duty_role[48];
    char shift_time[32];
} StaffAssignment;

typedef struct {
    int id;
    int event_id;
    int booking_id;
    int staff_id;
    char checkin_time[24];
    char notes[128];
} Attendance;

typedef struct {
    int id;
    int customer_id;
    int event_id;
    char subject[64];
    char description[160];
    char status[16]; /* Open / Resolved */
    char admin_resolution[160];
} Complaint;

typedef struct {
    int id;
    int event_id;
    int customer_id;
    int rating; /* 1-5 */
    char comment[160];
    char review_date[24];
} Review;

/* Global In-Memory Database State */
typedef struct {
    User *users;
    int user_count;

    Category *categories;
    int category_count;

    Event *events;
    int event_count;

    Booking *bookings;
    int booking_count;

    Payment *payments;
    int payment_count;

    Expense *expenses;
    int expense_count;

    StaffAssignment *assignments;
    int assignment_count;

    Attendance *attendances;
    int attendance_count;

    Complaint *complaints;
    int complaint_count;

    Review *reviews;
    int review_count;
} EMSDatabase;

/* Storage & Utility Functions (storage.c) */
void init_database(EMSDatabase *db);
void load_all_data(EMSDatabase *db);
void save_users(const EMSDatabase *db);
void save_categories(const EMSDatabase *db);
void save_events(const EMSDatabase *db);
void save_bookings(const EMSDatabase *db);
void save_payments(const EMSDatabase *db);
void save_expenses(const EMSDatabase *db);
void save_assignments(const EMSDatabase *db);
void save_attendance(const EMSDatabase *db);
void save_complaints(const EMSDatabase *db);
void save_reviews(const EMSDatabase *db);
void free_database(EMSDatabase *db);

void log_audit(int user_id, const char *role_name, const char *action);
void get_current_timestamp(char *buffer, size_t size);
void hash_password(const char *plain, char *out_hash, size_t size);
int validate_gmail(const char *email);
int validate_mobile_number(const char *phone);
int validate_password_policy(const char *password);
void sanitize_csv_field(char *str);
const char *get_role_name(int role);
const char *get_event_type_name(int type);
void generate_checksum(int booking_id, int event_id, int customer_id, char *out, size_t size);
void generate_bank_account(char *out, size_t size);

/* Safe Input Helpers (storage.c) */
int read_int(const char *prompt);
double read_double(const char *prompt);
void read_string(const char *prompt, char *buffer, size_t size);
void read_password(const char *prompt, char *buffer, size_t size);
void pause_screen(void);

/* Shared Profile Management (main.c) */
void manage_user_profile(EMSDatabase *db, User *current_user);

/* Role Dashboards */
void admin_dashboard(EMSDatabase *db);
void event_manager_dashboard(EMSDatabase *db, User *manager);
void event_staff_dashboard(EMSDatabase *db, User *staff);
void financial_officer_dashboard(EMSDatabase *db, User *officer);
void customer_dashboard(EMSDatabase *db, User *customer);

#endif /* EMS_H */