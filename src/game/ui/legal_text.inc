/* In-game legal documents summary and personal data consent version. */

#define LEGAL_DOCS_VERSION 2
#define LEGAL_OPERATOR_EN "Dima Gustenev"
/* Contact endpoint for personal data requests. */
#define LEGAL_CONTACT "github.com/andreibioazum-cell/C-Larp/issues"
#define LEGAL_PAGES 8
#define LEGAL_LINES 10
#define LEGAL_PAGE_CONSENT 5
#define LEGAL_PAGE_RIGHTS 6

static double docs_open;
/* Account screen mode (account.inc), 0 - closed; it sits over the documents. */
static double acct_open;
/* A playable session always has either a local or an online account. */
static void require_account_login(void);

static const char *const legal_en[LEGAL_PAGES][LEGAL_LINES + 1] = {
    {"Legal information", "\"Enjoer\". Age rating: 12+", "Rights holder and data operator:",
     LEGAL_OPERATOR_EN, "Requests: " LEGAL_CONTACT, "", "The game is free, nothing is sold for money;",
     "it is provided \"as is\", without warranty.", "By playing you accept the",
     "Terms of Use (pages 2-3).", ""},
    {"Terms of Use", "1. Age rating: 12+.", "   Under 14, play with the permission of",
     "   your parents (legal guardians).", "2. Chat and nicks must not contain swearing,",
     "   insults, threats, bullying, ads, links,", "   pornography, promotion of violence,",
     "   drugs, suicide, extremism or anything", "   prohibited by the laws of Russia.",
     "3. Cheats, hacking and bypassing are banned.", ""},
    {"Terms of Use (2)", "4. Violations lead to an account ban;", "   messages and nicks may be removed.",
     "5. Cups, candies and characters are game", "   items, not property and not money.",
     "6. Authors are responsible for their messages.", "7. The game may change or shut down;",
     "   the rights holder's liability is limited", "   to the extent permitted by law.",
     "8. The law of the Russian Federation applies.", "9. A new edition applies once published."},
    {"Personal data", "We process: nick, password (the sign-in", "service keeps only its hash), progress,",
     "settings, promo code, chat messages,", "the consent record.", "We do not collect: name, phone, email,",
     "location, contacts, device identifiers.", "No ads, no analytics, no trackers.",
     "Purposes: account, saving progress,", "leaderboard, online battles and chat.",
     "Legal basis: your consent (152-FZ, art. 6, 9)."},
    {"Storage and security", "Data travels over HTTPS only and is", "stored in Google Firebase; servers may",
     "be located outside Russia", "(cross-border transfer, 152-FZ art. 12).",
     "Kept while the account exists; the chat", "keeps only the latest room messages.",
     "Data is never sold or shared with third", "parties, except where the law requires.",
     "The password is kept on this device only.", ""},
    {"Consent to data processing", "By ticking the box at sign-in you freely,",
     "of your own will and in your interest give", "the operator consent to process the data",
     "from page 4: collect, record, store,", "update, use, transfer to the Firebase",
     "service and delete it - for the purposes", "on page 4, until you withdraw consent.",
     "Under 14, a parent gives the consent.", "", ""},
    {"Your rights", "You may learn what data about you is", "stored, demand that it is corrected,",
     "blocked or deleted, and withdraw your", "consent at any time (152-FZ art. 14, 21).",
     "Withdrawing consent deletes the account:", "the button below erases the account, the",
     "cloud profile and data on this device.", "Requests are answered within 10 working days.",
     "You may complain to Roskomnadzor.", ""},
    {"License and copyright", "The code, graphics, music, texts and", "characters belong to the rights holder.",
     "All rights reserved.", "Music and sound effects are made", "for the project without samples or",
     "borrowed recordings or melodies. Eclipse Of Two:", "author and rights holder Dmitry Gustenev.", "Copying, distributing or selling the game,",
     "its code and materials, or bypassing", "the protection is prohibited."},
};

static const char *legal_line(double page, double line) {
    int p = (int)page, l = (int)line;
    if (p < 0 || p >= LEGAL_PAGES || l < 0 || l > LEGAL_LINES) {
        return "";
    }
    return legal_en[p][l];
}

static const char *tr_legal(void) {
    return "Legal information";
}

static const char *tr_legal_prev(void) {
    return "Previous";
}

static const char *tr_legal_next(void) {
    return "Next";
}

static const char *tr_legal_close(void) {
    return "Close";
}

static const char *tr_legal_docs(void) {
    return "Documents";
}

static const char *tr_consent_given(void) {
    return "Your consent: given";
}

static const char *tr_consent_missing(void) {
    return "Your consent: not given";
}

static const char *tr_consent_box(void) {
    return "I consent to the processing of my personal data";
}

static const char *tr_consent_more(void) {
    return "Terms and data policy";
}

static const char *tr_consent_needed(void) {
    return "Tick the data processing consent box";
}

static const char *tr_consent_agree(void) {
    return "I consent";
}

static const char *tr_consent_refuse(void) {
    return "Refuse and sign out";
}

static const char *tr_delete_account(void) {
    return "Delete account and data";
}

static const char *tr_delete_busy(void) {
    return "Deleting...";
}

static const char *tr_delete_done(void) {
    return "Account and data deleted";
}

static const char *tr_delete_need_login(void) {
    return "Sign in first to delete your account.";
}

static const char *tr_age_mark(void) { return "12+"; }

static const char *tr_bad_nick_rules(void) {
    return "This nick breaks the game rules";
}
