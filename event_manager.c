#include "ems.h"

static int check_venue_conflict(const EMSDatabase *db, const char *venue, const char *date, const char *time_slot) {
    for (int i = 0; i < db->event_count; i++) {
        const Event *e = &db->events[i];
        if (strcmp(e->approval_status, "Rejected") == 0 || strcmp(e->approval_status, "Cancelled") == 0)
            continue;
        if (strcmp(e->venue, venue) == 0 && strcmp(e->date, date) == 0 && strcmp(e->time_slot, time_slot) == 0) {
            return 1;
        }
    }
    return 0;
}

static void manager_create_event(EMSDatabase *db, User *manager) {
    printf("\n=== CREATE NEW EVENT ===\n");
    printf("Select Event Type:\n");
    printf("1. Conference (Ticketed)\n");
    printf("2. Charity (Ticketed)\n");
    printf("3. Social Celebrations & Gatherings (Free - No Tickets)\n");
    printf("4. Concerts (Ticketed)\n");
    printf("5. Seminar (Ticketed)\n");
    printf("6. Occasion Celebration (Ticketed)\n");

    int etype;
    while (1) {
        etype = read_int("Enter Event Type (1-6): ");
        if (etype >= 1 && etype <= 6) break;
        printf("  [!] Invalid choice. Enter 1 to 6.\n");
    }

    Event ev;
    memset(&ev, 0, sizeof(Event));
    ev.id = (db->event_count == 0) ? 501 : db->events[db->event_count - 1].id + 1;
    ev.manager_id = manager->id;
    ev.event_type = etype;
    ev.is_free = (etype == TYPE_SOCIAL_GATHERING) ? 1 : 0;
    strcpy(ev.approval_status, "Pending");
    strcpy(ev.admin_remarks, "Awaiting Admin Review");

    read_string("Enter Event Name: ", ev.title, sizeof(ev.title));
    read_string("Enter Venue: ", ev.venue, sizeof(ev.venue));
    read_string("Enter Date (YYYY-MM-DD): ", ev.date, sizeof(ev.date));
    read_string("Enter Time Slot (e.g., 05:00 PM - 09:00 PM): ", ev.time_slot, sizeof(ev.time_slot));

    if (check_venue_conflict(db, ev.venue, ev.date, ev.time_slot)) {
        printf("\n  [!] VENUE CONFLICT: '%s' is already booked on %s during %s.\n", ev.venue, ev.date, ev.time_slot);
        pause_screen();
        return;
    }

    if (ev.is_free) {
        printf("\n--- Free Event Configuration (Social Celebrations & Gatherings) ---\n");
        int seats = read_int("Enter Total Available Seats: ");
        if (seats <= 0) seats = 50;
        ev.total_capacity = seats;
        ev.available_seats = seats;
        ev.seats_standard = seats;
    } else {
        printf("\n--- Ticket Tiers & Pricing Configuration ---\n");
        ev.price_vip = read_double("Enter VIP Ticket Price: ");
        ev.seats_vip = read_int("Enter VIP Seat Quota: ");

        ev.price_premium = read_double("Enter Premium Ticket Price: ");
        ev.seats_premium = read_int("Enter Premium Seat Quota: ");

        ev.price_standard = read_double("Enter Standard Ticket Price: ");
        ev.seats_standard = read_int("Enter Standard Seat Quota: ");

        ev.total_capacity = ev.seats_vip + ev.seats_premium + ev.seats_standard;
        ev.available_seats = ev.total_capacity;
    }

    ev.initial_expense = read_double("Enter Total Initial Event Expense / Budget: ");

    db->events = realloc(db->events, (size_t)(db->event_count + 1) * sizeof(Event));
    db->events[db->event_count++] = ev;
    save_events(db);

    /* Also log initial expense into expenses.csv */
    if (ev.initial_expense > 0.0) {
        Expense ex;
        ex.id = (db->expense_count == 0) ? 1 : db->expenses[db->expense_count - 1].id + 1;
        ex.event_id = ev.id;
        ex.manager_id = manager->id;
        strcpy(ex.description, "Initial Event Setup & Venue Budget");
        ex.amount = ev.initial_expense;
        get_current_timestamp(ex.expense_date, sizeof(ex.expense_date));
        db->expenses = realloc(db->expenses, (size_t)(db->expense_count + 1) * sizeof(Expense));
        db->expenses[db->expense_count++] = ex;
        save_expenses(db);
    }

    log_audit(manager->id, "Event Manager", "Created new event (Pending approval)");
    printf("\n  [+] Event #%d ('%s') submitted! Status: PENDING Admin approval.\n", ev.id, ev.title);
    pause_screen();
}

static void manager_view_my_events(const EMSDatabase *db, const User *manager) {
    printf("\n=== MY MANAGED EVENTS ===\n");
    printf("%-5s | %-22s | %-12s | %-10s | %-10s | %-10s\n",
           "ID", "Event Name", "Date", "Avail/Cap", "Expense", "Status");
    printf("------------------------------------------------------------------------------------\n");
    int count = 0;
    for (int i = 0; i < db->event_count; i++) {
        const Event *e = &db->events[i];
        if (e->manager_id == manager->id) {
            printf("%-5d | %-22.22s | %-12s | %3d/%-6d | %-10.2f | %-10s\n",
                   e->id, e->title, e->date, e->available_seats, e->total_capacity,
                   e->initial_expense, e->approval_status);
            count++;
        }
    }
    if (count == 0) printf("You have not created any events yet.\n");
    pause_screen();
}

static void manager_update_pricing_seats(EMSDatabase *db, User *manager) {
    int eid = read_int("\nEnter your Event ID to update prices/seats (0 to cancel): ");
    if (eid == 0) return;

    int idx = -1;
    for (int i = 0; i < db->event_count; i++) {
        if (db->events[i].id == eid && db->events[i].manager_id == manager->id) {
            idx = i;
            break;
        }
    }
    if (idx == -1) {
        printf("  [!] Event not found under your account.\n");
        pause_screen();
        return;
    }

    Event *ev = &db->events[idx];
    if (ev->is_free) {
        int new_seats = read_int("Enter Updated Total Seats: ");
        int sold = ev->total_capacity - ev->available_seats;
        if (new_seats < sold) {
            printf("  [!] Cannot reduce total seats below already booked seats (%d).\n", sold);
        } else {
            ev->total_capacity = new_seats;
            ev->seats_standard = new_seats - sold;
            ev->available_seats = new_seats - sold;
            save_events(db);
            log_audit(manager->id, "Event Manager", "Updated seats for free event");
            printf("  [+] Seat capacity updated!\n");
        }
    } else {
        printf("\nCurrent Prices -> VIP: %.2f | Premium: %.2f | Standard: %.2f\n",
               ev->price_vip, ev->price_premium, ev->price_standard);
        ev->price_vip = read_double("Enter New VIP Price: ");
        ev->price_premium = read_double("Enter New Premium Price: ");
        ev->price_standard = read_double("Enter New Standard Price: ");

        ev->seats_vip = read_int("Enter Updated Available VIP Seats: ");
        ev->seats_premium = read_int("Enter Updated Available Premium Seats: ");
        ev->seats_standard = read_int("Enter Updated Available Standard Seats: ");

        int sold = ev->total_capacity - ev->available_seats;
        ev->available_seats = ev->seats_vip + ev->seats_premium + ev->seats_standard;
        ev->total_capacity = sold + ev->available_seats;

        save_events(db);
        log_audit(manager->id, "Event Manager", "Updated ticket prices and seats");
        printf("  [+] Ticket prices and seats updated successfully!\n");
    }
    pause_screen();
}

static void manager_cancel_event(EMSDatabase *db, User *manager) {
    int eid = read_int("\nEnter your Event ID to cancel (0 to go back): ");
    if (eid == 0) return;

    for (int i = 0; i < db->event_count; i++) {
        if (db->events[i].id == eid && db->events[i].manager_id == manager->id) {
            strcpy(db->events[i].approval_status, "Cancelled");
            save_events(db);
            log_audit(manager->id, "Event Manager", "Cancelled scheduled event");
            printf("  [+] Event #%d marked as Cancelled.\n", eid);
            pause_screen();
            return;
        }
    }
    printf("  [!] Event not found.\n");
    pause_screen();
}

static void manager_assign_staff(EMSDatabase *db, User *manager) {
    printf("\n=== ASSIGN EVENT STAFF TO APPROVED EVENTS ===\n");
    int approved_found = 0;
    for (int i = 0; i < db->event_count; i++) {
        if (db->events[i].manager_id == manager->id && strcmp(db->events[i].approval_status, "Approved") == 0) {
            printf("Event ID: %d | %s (%s)\n", db->events[i].id, db->events[i].title, db->events[i].date);
            approved_found++;
        }
    }
    if (approved_found == 0) {
        printf("You have no Approved events yet. Wait for Admin approval first.\n");
        pause_screen();
        return;
    }

    int eid = read_int("\nEnter Approved Event ID: ");
    int valid_ev = 0;
    for (int i = 0; i < db->event_count; i++) {
        if (db->events[i].id == eid && db->events[i].manager_id == manager->id &&
            strcmp(db->events[i].approval_status, "Approved") == 0) {
            valid_ev = 1;
            break;
        }
    }
    if (!valid_ev) {
        printf("  [!] Invalid or unapproved Event ID.\n");
        pause_screen();
        return;
    }

    printf("\n--- Registered Event Staff ---\n");
    int staff_found = 0;
    for (int i = 0; i < db->user_count; i++) {
        if (db->users[i].role == ROLE_EVENT_STAFF) {
            printf("Staff ID: %d | Name: %s | Mobile: %s\n",
                   db->users[i].id, db->users[i].full_name, db->users[i].phone);
            staff_found++;
        }
    }
    if (staff_found == 0) {
        printf("No Event Staff accounts are registered in the system yet.\n");
        pause_screen();
        return;
    }

    int sid = read_int("Enter Staff ID to assign: ");
    int valid_staff = 0;
    for (int i = 0; i < db->user_count; i++) {
        if (db->users[i].id == sid && db->users[i].role == ROLE_EVENT_STAFF) {
            valid_staff = 1;
            break;
        }
    }
    if (!valid_staff) {
        printf("  [!] Invalid Staff ID.\n");
        pause_screen();
        return;
    }

    StaffAssignment sa;
    sa.id = (db->assignment_count == 0) ? 1 : db->assignments[db->assignment_count - 1].id + 1;
    sa.event_id = eid;
    sa.staff_id = sid;
    read_string("Enter Assigned Duty (e.g., Gate Check-In / Floor Coordinator): ", sa.duty_role, sizeof(sa.duty_role));
    read_string("Enter Shift Time (e.g., 04:30 PM - 09:30 PM): ", sa.shift_time, sizeof(sa.shift_time));

    db->assignments = realloc(db->assignments, (size_t)(db->assignment_count + 1) * sizeof(StaffAssignment));
    db->assignments[db->assignment_count++] = sa;
    save_assignments(db);
    log_audit(manager->id, "Event Manager", "Assigned Event Staff to approved event");
    printf("  [+] Staff ID %d assigned to Event #%d!\n", sid, eid);
    pause_screen();
}

static void manager_monitor_sales_expenses(EMSDatabase *db, User *manager) {
    printf("\n=== TICKET SALES & OPERATIONAL EXPENSES ===\n");
    for (int i = 0; i < db->event_count; i++) {
        Event *e = &db->events[i];
        if (e->manager_id != manager->id) continue;

        double sales = 0.0;
        int tickets_sold = 0;
        for (int j = 0; j < db->booking_count; j++) {
            if (db->bookings[j].event_id == e->id &&
                (strcmp(db->bookings[j].status, "Confirmed") == 0 || strcmp(db->bookings[j].status, "CheckedIn") == 0)) {
                sales += db->bookings[j].total_amount;
                tickets_sold += db->bookings[j].quantity;
            }
        }
        double extra_exp = 0.0;
        for (int k = 0; k < db->expense_count; k++) {
            if (db->expenses[k].event_id == e->id) {
                extra_exp += db->expenses[k].amount;
            }
        }
        printf("Event #%d: %s | Tickets Booked: %d | Ticket Revenue: %.2f | Total Expense: %.2f\n",
               e->id, e->title, tickets_sold, sales, extra_exp);
    }

    printf("\n1. Add Additional Expense to an Event\n0. Back\n");
    int ch = read_int("Select option: ");
    if (ch == 1) {
        int eid = read_int("Enter Event ID: ");
        for (int i = 0; i < db->event_count; i++) {
            if (db->events[i].id == eid && db->events[i].manager_id == manager->id) {
                Expense ex;
                ex.id = (db->expense_count == 0) ? 1 : db->expenses[db->expense_count - 1].id + 1;
                ex.event_id = eid;
                ex.manager_id = manager->id;
                read_string("Expense Description (e.g., Catering / Sound System): ", ex.description, sizeof(ex.description));
                ex.amount = read_double("Expense Amount: ");
                get_current_timestamp(ex.expense_date, sizeof(ex.expense_date));
                db->expenses = realloc(db->expenses, (size_t)(db->expense_count + 1) * sizeof(Expense));
                db->expenses[db->expense_count++] = ex;
                save_expenses(db);
                log_audit(manager->id, "Event Manager", "Recorded additional event expense");
                printf("  [+] Expense recorded!\n");
                break;
            }
        }
    }
    pause_screen();
}

void event_manager_dashboard(EMSDatabase *db, User *manager) {
    while (1) {
        printf("\n====================================================\n");
        printf("  Welcome to the system (Role name: Event Manager)\n");
        printf("  Logged in as: %s (ID: %d)\n", manager->full_name, manager->id);
        printf("====================================================\n");
        printf("1. Create Event (Configure Venue, Schedule, Tickets & Budget)\n");
        printf("2. View My Events & Approval Status\n");
        printf("3. Update Ticket Prices & Seats\n");
        printf("4. Cancel Scheduled Event\n");
        printf("5. Assign Event Staff (Approved Events)\n");
        printf("6. Monitor Sales & Manage Event Expenses\n");
        printf("7. Manage Profile\n");
        printf("0. Logout\n");
        printf("----------------------------------------------------\n");

        int choice = read_int("Select an option: ");
        switch (choice) {
            case 1: manager_create_event(db, manager); break;
            case 2: manager_view_my_events(db, manager); break;
            case 3: manager_update_pricing_seats(db, manager); break;
            case 4: manager_cancel_event(db, manager); break;
            case 5: manager_assign_staff(db, manager); break;
            case 6: manager_monitor_sales_expenses(db, manager); break;
            case 7: manage_user_profile(db, manager); break;
            case 0:
                log_audit(manager->id, "Event Manager", "Logged out");
                return;
            default:
                printf("  [!] Invalid selection.\n");
        }
    }
}