#include "ems.h"

static void staff_view_assigned_events(const EMSDatabase *db, const User *staff) {
    printf("\n=== MY ASSIGNED EVENTS & SCHEDULES ===\n");
    int count = 0;
    for (int i = 0; i < db->assignment_count; i++) {
        const StaffAssignment *sa = &db->assignments[i];
        if (sa->staff_id == staff->id) {
            for (int j = 0; j < db->event_count; j++) {
                if (db->events[j].id == sa->event_id) {
                    const Event *e = &db->events[j];
                    printf("Event #%d: %s\n", e->id, e->title);
                    printf("  Venue : %s | Date: %s | Event Time: %s\n", e->venue, e->date, e->time_slot);
                    printf("  Duty  : %s | Shift: %s | Status: %s\n", sa->duty_role, sa->shift_time, e->approval_status);
                    printf("------------------------------------------------------------------\n");
                    count++;
                }
            }
        }
    }
    if (count == 0) {
        printf("No events have been allocated to you yet.\n");
    }
    pause_screen();
}

static void staff_mark_attendance(EMSDatabase *db, User *staff) {
    printf("\n=== GATE TICKET VERIFICATION & ATTENDANCE ===\n");
    int bid = read_int("Enter Customer Booking ID: ");
    char checksum[32];
    read_string("Enter Ticket Checksum Code (e.g., CHK-123456): ", checksum, sizeof(checksum));

    int b_idx = -1;
    for (int i = 0; i < db->booking_count; i++) {
        if (db->bookings[i].id == bid) {
            b_idx = i;
            break;
        }
    }
    if (b_idx == -1) {
        printf("  [!] Booking ID #%d not found.\n", bid);
        pause_screen();
        return;
    }

    Booking *bk = &db->bookings[b_idx];
    if (strcmp(bk->checksum, checksum) != 0) {
        printf("  [!] SECURITY ALERT: Invalid Checksum Code! Entry denied.\n");
        pause_screen();
        return;
    }

    if (strcmp(bk->status, "CheckedIn") == 0) {
        printf("  [!] DUPLICATE SCAN BLOCKED: Booking #%d is already checked in.\n", bid);
        pause_screen();
        return;
    }

    if (strcmp(bk->status, "Confirmed") != 0) {
        printf("  [!] Booking status is '%s'. Cannot check in.\n", bk->status);
        pause_screen();
        return;
    }

    strcpy(bk->status, "CheckedIn");
    save_bookings(db);

    Attendance at;
    at.id = (db->attendance_count == 0) ? 1 : db->attendances[db->attendance_count - 1].id + 1;
    at.event_id = bk->event_id;
    at.booking_id = bk->id;
    at.staff_id = staff->id;
    get_current_timestamp(at.checkin_time, sizeof(at.checkin_time));
    strcpy(at.notes, "Gate Verified");

    db->attendances = realloc(db->attendances, (size_t)(db->attendance_count + 1) * sizeof(Attendance));
    db->attendances[db->attendance_count++] = at;
    save_attendance(db);

    log_audit(staff->id, "Event Staff", "Verified ticket and marked attendee CheckedIn");
    printf("  [+] SUCCESS! Booking #%d (%s x%d) marked as CheckedIn at %s.\n",
           bk->id, bk->tier_name, bk->quantity, at.checkin_time);
    pause_screen();
}

static void staff_submit_attendance_report(EMSDatabase *db, User *staff) {
    printf("\n=== SUBMIT POST-EVENT ATTENDANCE REPORT ===\n");
    int eid = read_int("Enter Assigned Event ID: ");

    int sold = 0, checked_in = 0;
    for (int i = 0; i < db->booking_count; i++) {
        if (db->bookings[i].event_id == eid) {
            if (strcmp(db->bookings[i].status, "Confirmed") == 0 || strcmp(db->bookings[i].status, "CheckedIn") == 0) {
                sold += db->bookings[i].quantity;
            }
            if (strcmp(db->bookings[i].status, "CheckedIn") == 0) {
                checked_in += db->bookings[i].quantity;
            }
        }
    }

    printf("Event #%d Summary -> Total Tickets Issued: %d | Actual Checked-In Attendees: %d\n",
           eid, sold, checked_in);
    char report_notes[128];
    read_string("Enter Final Attendance Report Notes: ", report_notes, sizeof(report_notes));

    Attendance at;
    at.id = (db->attendance_count == 0) ? 1 : db->attendances[db->attendance_count - 1].id + 1;
    at.event_id = eid;
    at.booking_id = 0;
    at.staff_id = staff->id;
    get_current_timestamp(at.checkin_time, sizeof(at.checkin_time));
    snprintf(at.notes, sizeof(at.notes), "SUMMARY (%d/%d): %s", checked_in, sold, report_notes);

    db->attendances = realloc(db->attendances, (size_t)(db->attendance_count + 1) * sizeof(Attendance));
    db->attendances[db->attendance_count++] = at;
    save_attendance(db);

    log_audit(staff->id, "Event Staff", "Submitted post-event attendance report");
    printf("  [+] Attendance report saved to %s!\n", FILE_ATTENDANCE);
    pause_screen();
}

void event_staff_dashboard(EMSDatabase *db, User *staff) {
    while (1) {
        printf("\n====================================================\n");
        printf("   Welcome to the system (Role name: Event Staff)\n");
        printf("   Logged in as: %s (ID: %d)\n", staff->full_name, staff->id);
        printf("====================================================\n");
        printf("1. View Assigned Events & Schedules\n");
        printf("2. Mark Attendance (Verify Ticket & Checksum)\n");
        printf("3. Submit Post-Event Attendance Report\n");
        printf("4. Manage Profile\n");
        printf("0. Logout\n");
        printf("----------------------------------------------------\n");

        int choice = read_int("Select an option: ");
        switch (choice) {
            case 1: staff_view_assigned_events(db, staff); break;
            case 2: staff_mark_attendance(db, staff); break;
            case 3: staff_submit_attendance_report(db, staff); break;
            case 4: manage_user_profile(db, staff); break;
            case 0:
                log_audit(staff->id, "Event Staff", "Logged out");
                return;
            default:
                printf("  [!] Invalid selection.\n");
        }
    }
}