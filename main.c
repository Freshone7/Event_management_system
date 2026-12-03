#include "ems.h"

static int select_role_menu(int allow_admin) {
    printf("\n--- Select Role ---\n");
    if (allow_admin) {
        printf("1. Admin\n");
    } else {
        printf("1. Admin (Registration Disabled - Fixed Admin Only)\n");
    }
    printf("2. Event Manager\n");
    printf("3. Event Staff\n");
    printf("4. Financial Officer\n");
    printf("5. Customer\n");
    if (allow_admin) {
        printf("0. Back to Main Menu\n");
    }

    while (1) {
        int r = read_int(allow_admin ? "Enter Role Number (0-5): " : "Enter Role Number (1-5): ");
        if (allow_admin && r == 0) return 0;
        if (r >= 1 && r <= 5) {
            if (!allow_admin && r == ROLE_ADMIN) {
                printf("  [!] Admin cannot self-register. Please choose roles 2 to 5.\n");
                continue;
            }
            return r;
        }
        printf("  [!] Invalid role selection.\n");
    }
}

void manage_user_profile(EMSDatabase *db, User *current_user) {
    while (1) {
        printf("\n============================================\n");
        printf("           MANAGE YOUR PROFILE\n");
        printf("============================================\n");
        printf("User ID       : %d\n", current_user->id);
        printf("Role          : %s\n", get_role_name(current_user->role));
        printf("Full Name     : %s\n", current_user->full_name);
        printf("Mobile Number : %s\n", current_user->phone);
        printf("Email         : %s\n", current_user->email);
        printf("--------------------------------------------\n");
        printf("1. Update Full Name\n");
        printf("2. Update Mobile Number\n");
        printf("3. Change Password\n");
        printf("0. Back to Dashboard\n");

        int choice = read_int("Select an option: ");
        if (choice == 0) break;

        if (choice == 1) {
            read_string("Enter New Full Name: ", current_user->full_name, sizeof(current_user->full_name));
            save_users(db);
            log_audit(current_user->id, get_role_name(current_user->role), "Updated profile full name");
            printf("  [+] Full Name updated successfully!\n");
        } else if (choice == 2) {
            char new_phone[24];
            while (1) {
                read_string("Enter New Mobile Number (up to 11 digits): ", new_phone, sizeof(new_phone));
                if (validate_mobile_number(new_phone)) {
                    strcpy(current_user->phone, new_phone);
                    break;
                }
                printf("  [!] Invalid mobile number. Enter digits only (maximum 11 digits).\n");
            }
            save_users(db);
            log_audit(current_user->id, get_role_name(current_user->role), "Updated profile mobile number");
            printf("  [+] Mobile Number updated successfully!\n");
        } else if (choice == 3) {
            char new_pass[64], confirm_pass[64];
            while (1) {
                read_password("Enter New Password (>=6 chars, 1 Upper, 1 Digit, 1 Special): ", new_pass, sizeof(new_pass));
                if (!validate_password_policy(new_pass)) {
                    printf("  [!] Password must be at least 6 characters with 1 uppercase, 1 digit, and 1 special character.\n");
                    continue;
                }
                read_password("Confirm New Password: ", confirm_pass, sizeof(confirm_pass));
                if (strcmp(new_pass, confirm_pass) != 0) {
                    printf("  [!] Passwords do not match. Try again.\n");
                    continue;
                }
                break;
            }
            hash_password(new_pass, current_user->password_hash, sizeof(current_user->password_hash));
            save_users(db);
            log_audit(current_user->id, get_role_name(current_user->role), "Changed account password");
            printf("  [+] Password updated securely!\n");
        } else {
            printf("  [!] Invalid option.\n");
        }
    }
}

static void register_user(EMSDatabase *db) {
    printf("\n============================================\n");
    printf("          NEW USER REGISTRATION\n");
    printf("============================================\n");

    int role = select_role_menu(0);

    User new_user;
    memset(&new_user, 0, sizeof(User));
    new_user.id = (db->user_count == 0) ? 1001 : db->users[db->user_count - 1].id + 1;
    new_user.role = role;

    if (role == ROLE_CUSTOMER) {
        strcpy(new_user.status, "Active");
    } else {
        strcpy(new_user.status, "Pending");
    }

    printf("\n--- Profile Setup ---\n");
    read_string("Enter Full Name: ", new_user.full_name, sizeof(new_user.full_name));

    while (1) {
        read_string("Enter Mobile Number (up to 11 digits): ", new_user.phone, sizeof(new_user.phone));
        if (validate_mobile_number(new_user.phone)) {
            break;
        }
        printf("  [!] Invalid mobile number. Enter digits only (maximum 11 digits).\n");
    }

    while (1) {
        read_string("Enter Gmail Address (must end with @gmail.com): ", new_user.email, sizeof(new_user.email));
        if (!validate_gmail(new_user.email)) {
            printf("  [!] Invalid email. Must contain '@gmail.com' at the end.\n");
            continue;
        }
        int exists = 0;
        for (int i = 0; i < db->user_count; i++) {
            if (strcmp(db->users[i].email, new_user.email) == 0) {
                exists = 1;
                break;
            }
        }
        if (exists) {
            printf("  [!] This Gmail is already registered.\n");
            continue;
        }
        break;
    }

    char pass[64], confirm[64];
    while (1) {
        read_password("Create Password (>=6 chars, 1 Capital, 1 Number, 1 Special): ", pass, sizeof(pass));
        if (!validate_password_policy(pass)) {
            printf("  [!] Weak password. Must have >=6 chars, 1 uppercase, 1 digit, and 1 special character.\n");
            continue;
        }
        read_password("Confirm Password: ", confirm, sizeof(confirm));
        if (strcmp(pass, confirm) != 0) {
            printf("  [!] Passwords do not match. Please re-enter.\n");
            continue;
        }
        break;
    }
    hash_password(pass, new_user.password_hash, sizeof(new_user.password_hash));

    printf("\n--- Extra Security Setup ---\n");
    read_string("Enter a Security Question (e.g., What is your pet's name?): ",
                new_user.security_question, sizeof(new_user.security_question));
    read_string("Enter Answer to Security Question: ",
                new_user.security_answer, sizeof(new_user.security_answer));

    User *tmp = realloc(db->users, (size_t)(db->user_count + 1) * sizeof(User));
    if (!tmp) {
        printf("  [!] Memory allocation error.\n");
        return;
    }
    db->users = tmp;
    db->users[db->user_count++] = new_user;
    save_users(db);

    log_audit(new_user.id, get_role_name(new_user.role), "Registered new account");
    printf("\n  [+] Registration Successful! Your User ID is %d (%s).\n", new_user.id, get_role_name(new_user.role));
    if (strcmp(new_user.status, "Pending") == 0) {
        printf("  [!] Note: Your %s account requires Admin approval before you can log in.\n",
               get_role_name(new_user.role));
    }
    pause_screen();
}

static void reset_password_for_user(EMSDatabase *db, User *target_user) {
    printf("\n--- Forgot Password (Security Question) ---\n");
    printf("Security Question: %s\n", target_user->security_question);
    char ans[64];
    read_string("Your Answer: ", ans, sizeof(ans));

    if (strcmp(ans, target_user->security_answer) != 0) {
        printf("  [!] Incorrect security answer.\n");
        pause_screen();
        return;
    }

    char new_pass[64], confirm[64];
    while (1) {
        read_password("Enter New Password (>=6 chars, 1 Capital, 1 Digit, 1 Special): ", new_pass, sizeof(new_pass));
        if (!validate_password_policy(new_pass)) {
            printf("  [!] Password does not meet complexity rules.\n");
            continue;
        }
        read_password("Confirm New Password: ", confirm, sizeof(confirm));
        if (strcmp(new_pass, confirm) != 0) {
            printf("  [!] Passwords do not match.\n");
            continue;
        }
        break;
    }
    hash_password(new_pass, target_user->password_hash, sizeof(target_user->password_hash));
    save_users(db);
    log_audit(target_user->id, get_role_name(target_user->role), "Reset password via security question");
    printf("  [+] Password reset successfully! You can now log in with your new password.\n");
    pause_screen();
}

static void login_user(EMSDatabase *db) {
    int role = select_role_menu(1);
    if (role == 0) return;

    if (role == ROLE_ADMIN) {
        char username[64], password[64];
        read_string("Enter Admin Username: ", username, sizeof(username));
        read_password("Enter Admin Password: ", password, sizeof(password));

        if (strcmp(username, "Admin") == 0 && strcmp(password, "Admin67") == 0) {
            log_audit(1, "Admin", "Admin logged into system");
            admin_dashboard(db);
        } else {
            printf("\n  [!] Access Denied: Invalid Admin credentials.\n");
            pause_screen();
        }
        return;
    }

    char email[64];
    read_string("Enter Registered Gmail: ", email, sizeof(email));

    int found_idx = -1;
    for (int i = 0; i < db->user_count; i++) {
        if (db->users[i].role == role && strcmp(db->users[i].email, email) == 0) {
            found_idx = i;
            break;
        }
    }

    if (found_idx == -1) {
        printf("\n  [!] No %s account found with that Gmail.\n", get_role_name(role));
        pause_screen();
        return;
    }

    User *logged_user = &db->users[found_idx];

    if (strcmp(logged_user->status, "Pending") == 0) {
        printf("\n  [!] ACCESS PENDING: Your %s account is awaiting Admin approval before login.\n",
               get_role_name(logged_user->role));
        pause_screen();
        return;
    }
    if (strcmp(logged_user->status, "Rejected") == 0) {
        printf("\n  [!] ACCESS DENIED: Your %s account registration was rejected by the Admin.\n",
               get_role_name(logged_user->role));
        pause_screen();
        return;
    }
    if (strcmp(logged_user->status, "Deactivated") == 0) {
        printf("\n  [!] ACCOUNT DEACTIVATED: Your %s account has been deactivated by the Admin.\n",
               get_role_name(logged_user->role));
        pause_screen();
        return;
    }

    printf("\n1. Enter Password\n");
    printf("2. Forgot Password\n");
    printf("0. Back\n");
    int action = read_int("Select option: ");

    if (action == 0) return;
    if (action == 2) {
        reset_password_for_user(db, logged_user);
        return;
    }
    if (action != 1) {
        printf("  [!] Invalid selection.\n");
        pause_screen();
        return;
    }

    char password[64], hashed[64];
    read_password("Enter Password: ", password, sizeof(password));
    hash_password(password, hashed, sizeof(hashed));

    if (strcmp(logged_user->password_hash, hashed) != 0) {
        printf("\n  [!] Incorrect password.\n");
        int recover = read_int("Press 1 for Forgot Password, or 0 to go back: ");
        if (recover == 1) {
            reset_password_for_user(db, logged_user);
        }
        return;
    }

    log_audit(logged_user->id, get_role_name(logged_user->role), "Logged into system");

    switch (role) {
        case ROLE_EVENT_MANAGER:
            event_manager_dashboard(db, logged_user);
            break;
        case ROLE_EVENT_STAFF:
            event_staff_dashboard(db, logged_user);
            break;
        case ROLE_FINANCIAL_OFFICER:
            financial_officer_dashboard(db, logged_user);
            break;
        case ROLE_CUSTOMER:
            customer_dashboard(db, logged_user);
            break;
    }
}

int main(void) {
    srand((unsigned int)time(NULL));
    EMSDatabase db;
    init_database(&db);
    load_all_data(&db);

    while (1) {
        printf("\n====================================================\n");
        printf("              EVENT MANAGEMENT SYSTEM \n");
        printf("====================================================\n");
        printf("1. Login\n");
        printf("2. Register (Sign Up)\n");
        printf("0. Exit System\n");
        printf("----------------------------------------------------\n");

        int choice = read_int("Enter your choice: ");
        switch (choice) {
            case 1:
                login_user(&db);
                break;
            case 2:
                register_user(&db);
                break;
            case 0:
                printf("\nSaving all data and exiting Event Management System. Goodbye!\n");
                free_database(&db);
                return 0;
            default:
                printf("  [!] Invalid selection. Please enter 0, 1, or 2.\n");
        }
    }
}