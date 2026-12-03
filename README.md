# Event Management System (EMS)

A modular, role-based console application built in **ISO C99** that automates end-to-end event planning, administrative approvals, tiered ticket booking, payment verification, on-site attendance check-in, and financial auditing using normalized local CSV storage.

---

## Key Features

### Role-Based Access Control (5 Actors)
* **Admin** *(Fixed Credentials — Self-Registration Disabled)*:
  * Approve or reject submitted events with remarks.
  * Approve, reject, deactivate, or permanently remove **Event Manager**, **Event Staff**, and **Financial Officer** accounts.
  * Manage master event categories (`Active` / `Inactive`).
  * Monitor global event occupancy, bookings, and platform-wide financials.
  * Resolve customer complaints and disputes.
  * Generate consolidated system reports and inspect security audit logs.
* **Event Manager** *(Requires Admin Approval)*:
  * Create, update, and cancel events across 6 categories (*Conference, Charity, Social Celebrations & Gatherings, Concerts, Seminar, Occasion Celebration*).
  * Automatic free-event configuration for *Social Celebrations & Gatherings* and 3-tier pricing (**VIP**, **Premium**, **Standard**) for ticketed events.
  * Automatic venue, date, and time-slot conflict detection to prevent double-booking.
  * Assign registered Event Staff members with specific gate/floor duties and shift schedules.
  * Log initial budgets and ongoing operational expenses while tracking real-time ticket sales.
* **Event Staff** *(Requires Admin Approval)*:
  * View assigned events, venues, duties, and shift timelines.
  * Verify customer **Booking ID** and anti-fraud **Checksum (`CHK-XXXXXX`)** at entry gates, transitioning status to `CheckedIn` and blocking duplicate scans.
  * Compile and submit post-event attendance reports.
* **Financial Officer** *(Requires Admin Approval)*:
  * Inspect complete payment and refund ledgers.
  * Track event revenue against logged expenses and initial budgets with automated **Profit / Loss** calculation.
  * Audit booking-to-payment consistency and export formatted financial statements (`financial_statement_report.txt`).
* **Customer** *(Instant Activation)*:
  * Browse Admin-approved events, schedules, seat availability, and average star ratings.
  * Reserve free seats or purchase **VIP**, **Premium**, or **Standard** tickets with atomic seat decrements.
  * Complete payments via **Mobile Banking** or generated 8-digit **Bank Payment** accounts with 5-digit verification codes.
  * Export formatted virtual E-Tickets (`ticket_<id>.txt`) with verification checksums.
  * Cancel confirmed bookings for refunds, submit 1–5 star ratings/reviews, and file dispute tickets.

### Security & Data Persistence
* **Masked Password Input (`****`)**: Cross-platform unbuffered keystroke capture (`<conio.h>` on Windows, `<termios.h>` on Linux/macOS).
* **Password Hashing & Policy**: Salted hash storage enforcing $\ge 6$ characters with at least 1 uppercase letter, 1 digit, and 1 special character.
* **Input Validation**: Enforces `@gmail.com` addresses, numeric mobile numbers up to 11 digits, CSV comma sanitization, and safe integer/floating-point input parsing.
* **Account Recovery & Audit Trail**: Security-question password reset inside the login workflow and append-only event logging in `audit_log.txt`.
* **Zero External Dependencies**: Pure C99 implementation with dynamic memory management (`realloc`/`free`) and atomic CSV persistence (`fflush`/`fclose`).

---

## Project Structure

```text
Event-Management-System/
├── ems.h                 # Data structures, constants, and shared function prototypes
├── storage.c             # CSV persistence engine, password masking/hashing, and input validators
├── main.c                # Entry point, role router, registration, login, and password recovery
├── admin.c               # Admin dashboard, actor approval/deactivation/removal, and oversight
├── event_manager.c       # Event creation, conflict detection, pricing tiers, and staff assignment
├── event_staff.c         # Staff schedules, gate checksum verification, and attendance reports
├── financial_officer.c   # Revenue/expense tracking, Profit/Loss calculation, and ledger audits
└── customer.c            # Event browsing, ticket booking, payment processing, and virtual tickets
```

---

## Getting Started

### Prerequisites
* **GCC** (MinGW on Windows, GCC/Clang on Linux or macOS) supporting the **C99** standard.

### Compilation & Execution

**Windows (PowerShell / Command Prompt):**
```powershell
gcc -std=c99 *.c -o ems.exe
.\ems.exe
```

**Linux / macOS:**
```bash
gcc -std=c99 *.c -o ems
./ems
```

---

## Default Admin Credentials

Self-registration is disabled for the Admin role. Use the built-in administrative credentials to log in and approve staff/manager accounts or events:

| Field | Value |
| :--- | :--- |
| **Role** | `1. Admin` |
| **Username** | `Admin` |
| **Password** | `Admin67` |

---

## Generated Runtime Files

On first run and during operation, the application automatically creates and maintains the following local files in the working directory:

* **Relational CSV Ledgers:** `users.csv`, `categories.csv`, `events.csv`, `bookings.csv`, `payments.csv`, `expenses.csv`, `staff_assignments.csv`, `attendance.csv`, `complaints.csv`, `reviews.csv`
* **Logs & Exports:** `audit_log.txt`, `ticket_<id>.txt`, `financial_statement_report.txt`
