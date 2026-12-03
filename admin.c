#include "ems.h"

static void admin_approve_reject_events(EMSDatabase *db) {
    printf("\n=== PENDING & ALL EVENTS FOR APPROVAL ===\n");
    int pending_count = 0;
    printf("%-5s | %-22s | %-18s | %-12s | %-10s | %-10s\n",
           "ID", "Title", "Venue", "Date", "Capacity", "Status");
    printf("----------------------------------------------------------------------------------------\n");
    for (int i = 0; i < db->event_count; i++) {
        Event *e = &db->events[i];
        printf("%-5d | %-22.22s | %-18.18s | %-12s | %-10d | %-10s\n",
               e->id, e->title, e->venue, e->date, e->total_capacity, e->approval_status);
        if (strcmp(e->approval_status, "Pending") == 0) pending_count++;
    }

    if (db->event_count == 0) {
        printf("No events found in the system.\n");
        pause_screen();
        return;
    }

    printf("\nPending Events Count: %d\n", pending_count);
    int eid = read_int("Enter Event ID to review (0 to go back): ");
    if (eid == 0) return;

    int idx = -1;
    for (int i = 0; i < db->event_count; i++) {
        if (db->events[i].id == eid) { idx = i; break; }
    }
    if (idx == -1) {
        printf("  [!] Event ID not found.\n");
        pause_screen();
        return;
    }

    Event *ev = &db->events[idx];
    printf("\n--- Event Details ---\n");
    printf("Event ID       : %d\n", ev->id);
    printf("Manager ID     : %d\n", ev->manager_id);
    printf("Type           : %s (%s)\n", get_event_type_name(ev->event_type), ev->is_free ? "Free" : "Ticketed");
    printf("Title          : %s\n", ev->title);
    printf("Venue          : %s\n", ev->venue);
    printf("Date & Time    : %s | %s\n", ev->date, ev->time_slot);
    printf("Total Capacity : %d (VIP: %d @ %.2f | Prem: %d @ %.2f | Std: %d @ %.2f)\n",
           ev->total_capacity, ev->seats_vip, ev->price_vip,
           ev->seats_premium, ev->price_premium, ev->seats_standard, ev->price_standard);
    printf("Initial Budget : %.2f\n", ev->initial_expense);
    printf("Current Status : %s\n", ev->approval_status);

    printf("\n1. Approve Event\n2. Reject Event\n0. Cancel\n");
    int decision = read_int("Enter decision: ");
    if (decision == 1) {
        strcpy(ev->approval_status, "Approved");
        read_string("Enter Approval Remarks: ", ev->admin_remarks, sizeof(ev->admin_remarks));
        save_events(db);
        log_audit(1, "Admin", "Approved event");
        printf("  [+] Event #%d has been APPROVED.\n", ev->id);
    } else if (decision == 2) {
        strcpy(ev->approval_status, "Rejected");
        read_string("Enter Rejection Reason: ", ev->admin_remarks, sizeof(ev->admin_remarks));
        save_events(db);
        log_audit(1, "Admin", "Rejected event");
        printf("  [-] Event #%d has been REJECTED.\n", ev->id);
    }
    pause_screen();
}

static void admin_manage_categories(EMSDatabase *db) {
    while (1) {
        printf("\n=== MASTER EVENT CATEGORIES ===\n");
        printf("%-5s | %-32s | %-10s | %s\n", "ID", "Category Name", "Status", "Description");
        printf("--------------------------------------------------------------------------------\n");
        for (int i = 0; i < db->category_count; i++) {
            Category *c = &db->categories[i];
            printf("%-5d | %-32s | %-10s | %s\n", c->id, c->name, c->status, c->description);
        }
        printf("\n1. Add New Category\n2. Toggle Active/Inactive Status\n0. Back\n");
        int ch = read_int("Select option: ");
        if (ch == 0) break;
        if (ch == 1) {
            Category c;
            c.id = (db->category_count == 0) ? 1 : db->categories[db->category_count - 1].id + 1;
            read_string("Category Name: ", c.name, sizeof(c.name));
            read_string("Description: ", c.description, sizeof(c.description));
            strcpy(c.status, "Active");
            db->categories = realloc(db->categories, (size_t)(db->category_count + 1) * sizeof(Category));
            db->categories[db->category_count++] = c;
            save_categories(db);
            log_audit(1, "Admin", "Added new event category");
            printf("  [+] Category added.\n");
        } else if (ch == 2) {
            int cid = read_int("Enter Category ID to toggle: ");
            for (int i = 0; i < db->category_count; i++) {
                if (db->categories[i].id == cid) {
                    if (strcmp(db->categories[i].status, "Active") == 0)
                        strcpy(db->categories[i].status, "Inactive");
                    else
                        strcpy(db->categories[i].status, "Active");
                    save_categories(db);
                    log_audit(1, "Admin", "Toggled category status");
                    printf("  [+] Category status updated to %s.\n", db->categories[i].status);
                    break;
                }
            }
        }
    }
}

static void admin_monitor_events_bookings(const EMSDatabase *db) {
    printf("\n=== GLOBAL EVENTS & OCCUPANCY DASHBOARD ===\n");
    printf("%-5s | %-22s | %-12s | %-10s | %-10s | %-10s\n",
           "ID", "Event Title", "Date", "Sold/Booked", "Available", "Status");
    printf("------------------------------------------------------------------------------------\n");
    for (int i = 0; i < db->event_count; i++) {
        const Event *e = &db->events[i];
        int booked = e->total_capacity - e->available_seats;
        printf("%-5d | %-22.22s | %-12s | %-10d | %-10d | %-10s\n",
               e->id, e->title, e->date, booked, e->available_seats, e->approval_status);
    }
    printf("\nTotal Platform Bookings Recorded: %d\n", db->booking_count);
    pause_screen();
}

static void admin_monitor_financials(const EMSDatabase *db) {
    printf("\n=== PLATFORM FINANCIAL OVERVIEW ===\n");
    double total_collected = 0.0, total_refunded = 0.0, total_expenses = 0.0;

    for (int i = 0; i < db->payment_count; i++) {
        if (strcmp(db->payments[i].status, "Paid") == 0)
            total_collected += db->payments[i].amount;
        else if (strcmp(db->payments[i].status, "Refunded") == 0)
            total_refunded += db->payments[i].amount;
    }
    for (int i = 0; i < db->event_count; i++) {
        total_expenses += db->events[i].initial_expense;
    }
    for (int i = 0; i < db->expense_count; i++) {
        total_expenses += db->expenses[i].amount;
    }

    printf("Total Ticket Revenue Collected : %.2f\n", total_collected);
    printf("Total Refunds Disbursed        : %.2f\n", total_refunded);
    printf("Total Logged Event Expenses    : %.2f\n", total_expenses);
    printf("Net Platform Balance           : %.2f\n", (total_collected - total_refunded) - total_expenses);
    pause_screen();
}

static void admin_manage_complaints(EMSDatabase *db) {
    printf("\n=== CUSTOMER COMPLAINTS & DISPUTES ===\n");
    if (db->complaint_count == 0) {
        printf("No complaints or refund disputes submitted.\n");
        pause_screen();
        return;
    }
    for (int i = 0; i < db->complaint_count; i++) {
        Complaint *c = &db->complaints[i];
        printf("#%d | CustID:%d | EventID:%d | [%s] %s: %s (Resolution: %s)\n",
               c->id, c->customer_id, c->event_id, c->status, c->subject, c->description, c->admin_resolution);
    }
    int tid = read_int("\nEnter Complaint Ticket ID to resolve (0 to go back): ");
    if (tid == 0) return;

    for (int i = 0; i < db->complaint_count; i++) {
        if (db->complaints[i].id == tid) {
            read_string("Enter Admin Resolution Notes: ", db->complaints[i].admin_resolution, sizeof(db->complaints[i].admin_resolution));
            strcpy(db->complaints[i].status, "Resolved");
            save_complaints(db);
            log_audit(1, "Admin", "Resolved customer complaint");
            printf("  [+] Complaint #%d marked as Resolved.\n", tid);
            break;
        }
    }
    pause_screen();
}

static void admin_generate_system_report(const EMSDatabase *db) {
    printf("\n============================================\n");
    printf("       CONSOLIDATED SYSTEM REPORT\n");
    printf("============================================\n");
    int approved = 0, pending = 0, rejected = 0;
    for (int i = 0; i < db->event_count; i++) {
        if (strcmp(db->events[i].approval_status, "Approved") == 0) approved++;
        else if (strcmp(db->events[i].approval_status, "Pending") == 0) pending++;
        else if (strcmp(db->events[i].approval_status, "Rejected") == 0) rejected++;
    }
    printf("Registered Users : %d\n", db->user_count);
    printf("Total Events     : %d (Approved: %d | Pending: %d | Rejected: %d)\n",
           db->event_count, approved, pending, rejected);
    printf("Total Bookings   : %d\n", db->booking_count);
    printf("Total Payments   : %d\n", db->payment_count);
    printf("Total Reviews    : %d\n", db->review_count);
    log_audit(1, "Admin", "Generated system summary report");
    pause_screen();
}

static void admin_view_audit_logs(void) {
    printf("\n=== SYSTEM SECURITY AUDIT LOGS ===\n");
    FILE *fp = fopen(FILE_AUDIT, "r");
    if (!fp) {
        printf("No audit logs recorded yet.\n");
        pause_screen();
        return;
    }
    char line[256];
    int count = 0;
    while (fgets(line, sizeof(line), fp)) {
        printf("%s", line);
        count++;
    }
    fclose(fp);
    if (count == 0) printf("Audit log is empty.\n");
    pause_screen();
}

static void admin_manage_user_accounts(EMSDatabase *db) {
    while (1) {
        printf("\n=== MANAGE ACTORS (EVENT MANAGER / EVENT STAFF / FINANCIAL OFFICER) ===\n");
        int actor_count = 0;
        int pending_count = 0;

        printf("%-6s | %-20s | %-18s | %-12s | %-22s | %-12s\n",
               "UserID", "Full Name", "Role", "Mobile", "Gmail", "Status");
        printf("-----------------------------------------------------------------------------------------------------\n");

        for (int i = 0; i < db->user_count; i++) {
            User *u = &db->users[i];
            if (u->role == ROLE_EVENT_MANAGER || u->role == ROLE_EVENT_STAFF || u->role == ROLE_FINANCIAL_OFFICER) {
                printf("%-6d | %-20.20s | %-18s | %-12s | %-22.22s | %-12s\n",
                       u->id, u->full_name, get_role_name(u->role), u->phone, u->email, u->status);
                actor_count++;
                if (strcmp(u->status, "Pending") == 0) pending_count++;
            }
        }

        if (actor_count == 0) {
            printf("No Event Manager, Event Staff, or Financial Officer accounts found.\n");
            pause_screen();
            return;
        }

        printf("\nPending Approvals: %d\n", pending_count);
        int uid = read_int("Enter User ID to manage (0 to go back): ");
        if (uid == 0) return;

        int idx = -1;
        for (int i = 0; i < db->user_count; i++) {
            if (db->users[i].id == uid &&
                (db->users[i].role == ROLE_EVENT_MANAGER ||
                 db->users[i].role == ROLE_EVENT_STAFF ||
                 db->users[i].role == ROLE_FINANCIAL_OFFICER)) {
                idx = i;
                break;
            }
        }

        if (idx == -1) {
            printf("  [!] Invalid User ID (must be an Event Manager, Event Staff, or Financial Officer).\n");
            pause_screen();
            continue;
        }

        User *target = &db->users[idx];
        printf("\nSelected Actor: %s (ID: %d | Role: %s | Current Status: %s)\n",
               target->full_name, target->id, get_role_name(target->role), target->status);
        printf("1. Approve / Activate Account (Allow Login)\n");
        printf("2. Reject Account (Deny New Registration)\n");
        printf("3. Deactivate Account (Suspend Login Access)\n");
        printf("4. Remove Account Permanently (Delete from System)\n");
        printf("0. Cancel\n");

        int decision = read_int("Enter decision: ");
        if (decision == 1) {
            strcpy(target->status, "Active");
            save_users(db);
            log_audit(1, "Admin", "Approved/Activated actor account");
            printf("  [+] User #%d (%s) is now ACTIVE and can log in.\n", target->id, target->full_name);
        } else if (decision == 2) {
            strcpy(target->status, "Rejected");
            save_users(db);
            log_audit(1, "Admin", "Rejected actor registration");
            printf("  [-] User #%d (%s) registration has been REJECTED.\n", target->id, target->full_name);
        } else if (decision == 3) {
            strcpy(target->status, "Deactivated");
            save_users(db);
            log_audit(1, "Admin", "Deactivated actor account");
            printf("  [!] User #%d (%s) has been DEACTIVATED and can no longer log in.\n", target->id, target->full_name);
        } else if (decision == 4) {
            int confirm = read_int("Are you sure you want to permanently remove this user? (1 = Yes, 0 = No): ");
            if (confirm == 1) {
                int removed_id = target->id;
                char removed_name[64];
                strcpy(removed_name, target->full_name);

                for (int j = idx; j < db->user_count - 1; j++) {
                    db->users[j] = db->users[j + 1];
                }
                db->user_count--;
                if (db->user_count == 0) {
                    free(db->users);
                    db->users = NULL;
                } else {
                    User *shrunk = realloc(db->users, (size_t)db->user_count * sizeof(User));
                    if (shrunk) db->users = shrunk;
                }
                save_users(db);
                log_audit(1, "Admin", "Permanently removed actor account");
                printf("  [-] User #%d (%s) has been permanently REMOVED from the system.\n", removed_id, removed_name);
            } else {
                printf("  [*] Removal cancelled.\n");
            }
        }
        pause_screen();
    }
}

void admin_dashboard(EMSDatabase *db) {
    while (1) {
        printf("\n====================================================\n");
        printf("                   WELCOME ADMIN\n");
        printf("====================================================\n");
        printf("1. Approve or Reject Events\n");
        printf("2. Manage Event Categories\n");
        printf("3. Monitor All Events & Bookings\n");
        printf("4. Monitor Financial Transactions\n");
        printf("5. Manage Complaints & Disputes\n");
        printf("6. Generate System Reports\n");
        printf("7. View Audit Logs\n");
        printf("8. Manage Accounts(Staff/Customer) (Approve / Deactivate / Remove)\n");
        printf("0. Logout\n");
        printf("----------------------------------------------------\n");

        int choice = read_int("Select an option: ");
        switch (choice) {
            case 1: admin_approve_reject_events(db); break;
            case 2: admin_manage_categories(db); break;
            case 3: admin_monitor_events_bookings(db); break;
            case 4: admin_monitor_financials(db); break;
            case 5: admin_manage_complaints(db); break;
            case 6: admin_generate_system_report(db); break;
            case 7: admin_view_audit_logs(); break;
            case 8: admin_manage_user_accounts(db); break;
            case 0:
                log_audit(1, "Admin", "Admin logged out");
                return;
            default:
                printf("  [!] Invalid selection.\n");
        }
    }
}