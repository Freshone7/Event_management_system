#include "ems.h"

static void display_and_export_virtual_ticket(const User *customer, const Event *ev, const Booking *bk) {
    printf("\n====================================================\n");
    printf("              OFFICIAL VIRTUAL E-TICKET\n");
    printf("====================================================\n");
    printf("Booking ID    : %d (Checksum: %s)\n", bk->id, bk->checksum);
    printf("Name          : %s\n", customer->full_name);
    printf("Mobile Number : %s\n", customer->phone);
    printf("Event         : %s\n", ev->title);
    printf("Venue         : %s\n", ev->venue);
    printf("Time and Date : %s | %s\n", ev->time_slot, ev->date);
    printf("Ticket type   : %s (Qty: %d)\n", bk->tier_name, bk->quantity);
    printf("QR Code       : [Coming Soon]\n");
    printf("====================================================\n");

    char filename[64];
    snprintf(filename, sizeof(filename), "ticket_%d.txt", bk->id);
    FILE *fp = fopen(filename, "w");
    if (fp) {
        fprintf(fp, "====================================================\n");
        fprintf(fp, "              OFFICIAL VIRTUAL E-TICKET\n");
        fprintf(fp, "====================================================\n");
        fprintf(fp, "Booking ID    : %d (Checksum: %s)\n", bk->id, bk->checksum);
        fprintf(fp, "Name          : %s\n", customer->full_name);
        fprintf(fp, "Mobile Number : %s\n", customer->phone);
        fprintf(fp, "Event         : %s\n", ev->title);
        fprintf(fp, "Venue         : %s\n", ev->venue);
        fprintf(fp, "Time and Date : %s | %s\n", ev->time_slot, ev->date);
        fprintf(fp, "Ticket type   : %s (Qty: %d)\n", bk->tier_name, bk->quantity);
        fprintf(fp, "QR Code       : [Coming Soon]\n");
        fprintf(fp, "====================================================\n");
        fflush(fp);
        fclose(fp);
        printf("  [+] Virtual ticket also saved to '%s'.\n", filename);
    }
}

static double get_event_avg_rating(const EMSDatabase *db, int event_id) {
    int sum = 0, cnt = 0;
    for (int i = 0; i < db->review_count; i++) {
        if (db->reviews[i].event_id == event_id) {
            sum += db->reviews[i].rating;
            cnt++;
        }
    }
    return (cnt == 0) ? 0.0 : (double)sum / cnt;
}

static void customer_browse_events(const EMSDatabase *db) {
    printf("\n=== APPROVED UPCOMING EVENTS ===\n");
    int found = 0;
    printf("%-5s | %-22s | %-16s | %-12s | %-8s | %-8s | %-6s\n",
           "ID", "Event Name", "Venue", "Date", "Type", "Avail", "Rating");
    printf("-----------------------------------------------------------------------------------------\n");
    for (int i = 0; i < db->event_count; i++) {
        const Event *e = &db->events[i];
        if (strcmp(e->approval_status, "Approved") == 0) {
            double avg = get_event_avg_rating(db, e->id);
            printf("%-5d | %-22.22s | %-16.16s | %-12s | %-8s | %-8d | %.1f/5\n",
                   e->id, e->title, e->venue, e->date,
                   e->is_free ? "FREE" : "PAID", e->available_seats, avg);
            found++;
        }
    }
    if (found == 0) printf("No approved events are currently open for booking.\n");
    pause_screen();
}

static void customer_book_and_pay(EMSDatabase *db, User *customer) {
    printf("\n=== BOOK EVENT TICKETS ===\n");
    int count = 0;
    for (int i = 0; i < db->event_count; i++) {
        const Event *e = &db->events[i];
        if (strcmp(e->approval_status, "Approved") == 0) {
            printf("ID: %d | %s | Venue: %s | Date: %s | %s | Available Seats: %d\n",
                   e->id, e->title, e->venue, e->date, e->is_free ? "FREE" : "PAID", e->available_seats);
            count++;
        }
    }
    if (count == 0) {
        printf("No approved events available.\n");
        pause_screen();
        return;
    }

    int eid = read_int("\nEnter Event ID to select (0 to cancel): ");
    if (eid == 0) return;

    int idx = -1;
    for (int i = 0; i < db->event_count; i++) {
        if (db->events[i].id == eid && strcmp(db->events[i].approval_status, "Approved") == 0) {
            idx = i;
            break;
        }
    }
    if (idx == -1) {
        printf("  [!] Invalid Event ID.\n");
        pause_screen();
        return;
    }

    Event *ev = &db->events[idx];
    if (ev->available_seats <= 0) {
        printf("  [!] Sorry, this event is SOLD OUT (0 seats available).\n");
        pause_screen();
        return;
    }

    /* Case 1: Free Event (Social Celebrations & Gatherings) */
    if (ev->is_free) {
        printf("\n--- Free Event Seat Reservation ---\n");
        printf("Event           : %s\n", ev->title);
        printf("Available Seats : %d / %d\n", ev->available_seats, ev->total_capacity);
        printf("1. Confirm & Book 1 Seat (Free)\n");
        printf("0. Cancel\n");
        int confirm = read_int("Enter your choice: ");
        if (confirm != 1) return;

        ev->available_seats -= 1;
        if (ev->seats_standard > 0) ev->seats_standard -= 1;
        save_events(db);

        Booking bk;
        bk.id = (db->booking_count == 0) ? 7001 : db->bookings[db->booking_count - 1].id + 1;
        bk.event_id = ev->id;
        bk.customer_id = customer->id;
        strcpy(bk.tier_name, "Free");
        bk.quantity = 1;
        bk.total_amount = 0.0;
        get_current_timestamp(bk.booking_date, sizeof(bk.booking_date));
        strcpy(bk.status, "Confirmed");
        generate_checksum(bk.id, ev->id, customer->id, bk.checksum, sizeof(bk.checksum));

        db->bookings = realloc(db->bookings, (size_t)(db->booking_count + 1) * sizeof(Booking));
        db->bookings[db->booking_count++] = bk;
        save_bookings(db);

        log_audit(customer->id, "Customer", "Booked seat for Free event");
        printf("\n  [+] Seat Booked Successfully!\n");
        display_and_export_virtual_ticket(customer, ev, &bk);
        pause_screen();
        return;
    }

    /* Case 2: Paid Event */
    printf("\n--- Select Ticket Category ---\n");
    printf("1. VIP      - Price: %.2f (Available: %d)\n", ev->price_vip, ev->seats_vip);
    printf("2. Premium  - Price: %.2f (Available: %d)\n", ev->price_premium, ev->seats_premium);
    printf("3. Standard - Price: %.2f (Available: %d)\n", ev->price_standard, ev->seats_standard);
    printf("0. Cancel\n");

    int tier_choice = read_int("Select Ticket Type (1-3): ");
    if (tier_choice < 1 || tier_choice > 3) return;

    const char *tier_label = "";
    double unit_price = 0.0;
    int *tier_seats = NULL;

    if (tier_choice == 1) {
        tier_label = "VIP";
        unit_price = ev->price_vip;
        tier_seats = &ev->seats_vip;
    } else if (tier_choice == 2) {
        tier_label = "Premium";
        unit_price = ev->price_premium;
        tier_seats = &ev->seats_premium;
    } else {
        tier_label = "Standard";
        unit_price = ev->price_standard;
        tier_seats = &ev->seats_standard;
    }

    if (*tier_seats <= 0) {
        printf("  [!] %s tickets are sold out.\n", tier_label);
        pause_screen();
        return;
    }

    int qty = read_int("Enter Ticket Quantity: ");
    if (qty <= 0 || qty > *tier_seats) {
        printf("  [!] Invalid quantity. Available %s seats: %d\n", tier_label, *tier_seats);
        pause_screen();
        return;
    }

    double total_payable = unit_price * qty;

    /* Payment Gateway Interface */
    printf("\n====================================================\n");
    printf("                 PAYMENT INTERFACE\n");
    printf("====================================================\n");
    printf("Selected Ticket : %s x %d\n", tier_label, qty);
    printf("Total Amount    : %.2f\n", total_payable);
    printf("Select Payment Method:\n");
    printf("1. Mobile Banking\n");
    printf("2. Bank Payment\n");
    printf("0. Cancel Payment\n");

    int pay_method = read_int("Enter Payment Method (1-2): ");
    if (pay_method != 1 && pay_method != 2) return;

    char method_name[32];
    char account_ref[32];
    if (pay_method == 1) {
        strcpy(method_name, "Mobile Banking");
        strcpy(account_ref, "01744444444");
        printf("\nMake payment: %s\n", account_ref);
    } else {
        strcpy(method_name, "Bank Payment");
        generate_bank_account(account_ref, sizeof(account_ref));
        printf("\nMake payment: %s\n", account_ref);
    }
    printf("Amount to Pay : %.2f\n", total_payable);

    int pin_code = read_int("Enter 5-digit payment verification code: ");
    if (pin_code < 10000 || pin_code > 99999) {
        printf("\n  [!] Payment Failed: Code must be exactly 5 digits.\n");
        pause_screen();
        return;
    }

    printf("\n  [+] Payment is Successful!\n");

    /* Atomic Seat Decrement & Persistence */
    *tier_seats -= qty;
    ev->available_seats -= qty;
    save_events(db);

    Booking bk;
    bk.id = (db->booking_count == 0) ? 7001 : db->bookings[db->booking_count - 1].id + 1;
    bk.event_id = ev->id;
    bk.customer_id = customer->id;
    strcpy(bk.tier_name, tier_label);
    bk.quantity = qty;
    bk.total_amount = total_payable;
    get_current_timestamp(bk.booking_date, sizeof(bk.booking_date));
    strcpy(bk.status, "Confirmed");
    generate_checksum(bk.id, ev->id, customer->id, bk.checksum, sizeof(bk.checksum));

    db->bookings = realloc(db->bookings, (size_t)(db->booking_count + 1) * sizeof(Booking));
    db->bookings[db->booking_count++] = bk;
    save_bookings(db);

    Payment pay;
    pay.id = (db->payment_count == 0) ? 9001 : db->payments[db->payment_count - 1].id + 1;
    pay.booking_id = bk.id;
    pay.customer_id = customer->id;
    pay.amount = total_payable;
    strcpy(pay.method, method_name);
    strcpy(pay.account_ref, account_ref);
    strcpy(pay.payment_date, bk.booking_date);
    strcpy(pay.status, "Paid");

    db->payments = realloc(db->payments, (size_t)(db->payment_count + 1) * sizeof(Payment));
    db->payments[db->payment_count++] = pay;
    save_payments(db);

    log_audit(customer->id, "Customer", "Completed ticket payment and generated virtual ticket");
    display_and_export_virtual_ticket(customer, ev, &bk);
    pause_screen();
}

static void customer_view_history_and_tickets(const EMSDatabase *db, const User *customer) {
    printf("\n=== MY BOOKING & PAYMENT HISTORY ===\n");
    int count = 0;
    for (int i = 0; i < db->booking_count; i++) {
        const Booking *b = &db->bookings[i];
        if (b->customer_id == customer->id) {
            printf("Booking #%d | EventID: %d | Tier: %s x%d | Paid: %.2f | Status: %s | Checksum: %s\n",
                   b->id, b->event_id, b->tier_name, b->quantity, b->total_amount, b->status, b->checksum);
            count++;
        }
    }
    if (count == 0) {
        printf("You have no bookings yet.\n");
        pause_screen();
        return;
    }

    int bid = read_int("\nEnter Booking ID to reprint Virtual Ticket (0 to go back): ");
    if (bid == 0) return;

    for (int i = 0; i < db->booking_count; i++) {
        if (db->bookings[i].id == bid && db->bookings[i].customer_id == customer->id) {
            for (int j = 0; j < db->event_count; j++) {
                if (db->events[j].id == db->bookings[i].event_id) {
                    display_and_export_virtual_ticket(customer, &db->events[j], &db->bookings[i]);
                    break;
                }
            }
            break;
        }
    }
    pause_screen();
}

static void customer_cancel_and_refund(EMSDatabase *db, User *customer) {
    printf("\n=== CANCEL BOOKING & REQUEST REFUND ===\n");
    int bid = read_int("Enter Booking ID to cancel (0 to go back): ");
    if (bid == 0) return;

    int b_idx = -1;
    for (int i = 0; i < db->booking_count; i++) {
        if (db->bookings[i].id == bid && db->bookings[i].customer_id == customer->id) {
            b_idx = i;
            break;
        }
    }
    if (b_idx == -1) {
        printf("  [!] Booking not found.\n");
        pause_screen();
        return;
    }

    Booking *bk = &db->bookings[b_idx];
    if (strcmp(bk->status, "Confirmed") != 0) {
        printf("  [!] Only 'Confirmed' bookings can be cancelled (Current: %s).\n", bk->status);
        pause_screen();
        return;
    }

    strcpy(bk->status, (bk->total_amount > 0.0) ? "Refunded" : "Cancelled");
    save_bookings(db);

    /* Release seats back to event inventory */
    for (int i = 0; i < db->event_count; i++) {
        if (db->events[i].id == bk->event_id) {
            db->events[i].available_seats += bk->quantity;
            if (strcmp(bk->tier_name, "VIP") == 0) db->events[i].seats_vip += bk->quantity;
            else if (strcmp(bk->tier_name, "Premium") == 0) db->events[i].seats_premium += bk->quantity;
            else db->events[i].seats_standard += bk->quantity;
            save_events(db);
            break;
        }
    }

    for (int j = 0; j < db->payment_count; j++) {
        if (db->payments[j].booking_id == bk->id) {
            strcpy(db->payments[j].status, "Refunded");
            save_payments(db);
            break;
        }
    }

    log_audit(customer->id, "Customer", "Cancelled booking and processed refund");
    printf("  [+] Booking #%d cancelled and seats released back to inventory.\n", bid);
    pause_screen();
}

static void customer_submit_review(EMSDatabase *db, User *customer) {
    printf("\n=== SUBMIT POST-EVENT RATING & FEEDBACK ===\n");
    int attended_count = 0;
    for (int i = 0; i < db->booking_count; i++) {
        const Booking *b = &db->bookings[i];
        if (b->customer_id == customer->id &&
            (strcmp(b->status, "CheckedIn") == 0 || strcmp(b->status, "Confirmed") == 0)) {
            printf("Booking #%d | Event ID: %d | Status: %s\n", b->id, b->event_id, b->status);
            attended_count++;
        }
    }
    if (attended_count == 0) {
        printf("You have no eligible events to review.\n");
        pause_screen();
        return;
    }

    int eid = read_int("Enter Event ID to rate (0 to cancel): ");
    if (eid == 0) return;

    int rating;
    while (1) {
        rating = read_int("Enter Rating (1 to 5 Stars): ");
        if (rating >= 1 && rating <= 5) break;
        printf("  [!] Please enter a rating between 1 and 5.\n");
    }

    Review rev;
    rev.id = (db->review_count == 0) ? 1 : db->reviews[db->review_count - 1].id + 1;
    rev.event_id = eid;
    rev.customer_id = customer->id;
    rev.rating = rating;
    read_string("Enter Your Feedback Comment: ", rev.comment, sizeof(rev.comment));
    get_current_timestamp(rev.review_date, sizeof(rev.review_date));

    db->reviews = realloc(db->reviews, (size_t)(db->review_count + 1) * sizeof(Review));
    db->reviews[db->review_count++] = rev;
    save_reviews(db);

    log_audit(customer->id, "Customer", "Submitted event rating and review");
    printf("  [+] Thank you! Your %d-star review has been recorded.\n", rating);
    pause_screen();
}

static void customer_submit_complaint(EMSDatabase *db, User *customer) {
    printf("\n=== SUBMIT COMPLAINT OR DISPUTE ===\n");
    Complaint c;
    c.id = (db->complaint_count == 0) ? 101 : db->complaints[db->complaint_count - 1].id + 1;
    c.customer_id = customer->id;
    c.event_id = read_int("Enter Related Event ID: ");
    read_string("Enter Subject: ", c.subject, sizeof(c.subject));
    read_string("Enter Detailed Description: ", c.description, sizeof(c.description));
    strcpy(c.status, "Open");
    strcpy(c.admin_resolution, "Pending");

    db->complaints = realloc(db->complaints, (size_t)(db->complaint_count + 1) * sizeof(Complaint));
    db->complaints[db->complaint_count++] = c;
    save_complaints(db);

    log_audit(customer->id, "Customer", "Submitted complaint/dispute ticket");
    printf("  [+] Complaint Ticket #%d submitted to Admin.\n", c.id);
    pause_screen();
}

void customer_dashboard(EMSDatabase *db, User *customer) {
    while (1) {
        printf("\n====================================================\n");
        printf("     Welcome to the system (Role name: Customer)\n");
        printf("     Logged in as: %s (ID: %d)\n", customer->full_name, customer->id);
        printf("====================================================\n");
        printf("1. Browse Approved Events & Ratings\n");
        printf("2. Book Tickets & Make Payment (Free / Paid)\n");
        printf("3. View Booking & Payment History / Virtual Tickets\n");
        printf("4. Request Cancellation & Refund\n");
        printf("5. Submit Event Rating & Feedback\n");
        printf("6. Submit Complaint / Dispute\n");
        printf("7. Manage Profile\n");
        printf("0. Logout\n");
        printf("----------------------------------------------------\n");

        int choice = read_int("Select an option: ");
        switch (choice) {
            case 1: customer_browse_events(db); break;
            case 2: customer_book_and_pay(db, customer); break;
            case 3: customer_view_history_and_tickets(db, customer); break;
            case 4: customer_cancel_and_refund(db, customer); break;
            case 5: customer_submit_review(db, customer); break;
            case 6: customer_submit_complaint(db, customer); break;
            case 7: manage_user_profile(db, customer); break;
            case 0:
                log_audit(customer->id, "Customer", "Logged out");
                return;
            default:
                printf("  [!] Invalid selection.\n");
        }
    }
}