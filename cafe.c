/* Cafe Management System  |  compile: gcc main.c -o cafe */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct Item {                       /* menu: linked list */
    int id, stock, sold;
    char name[30], category[20];
    float price, cost;
    struct Item *next;
};
struct User {
    char name[20], pass[20], role[10], phone[15];
    struct User *next;
};

struct Item *menu = NULL;
struct User *users = NULL;

/* read one line of text */
void readText(const char *msg, char *s, int size) {
    printf("%s", msg);
    if (!fgets(s, size, stdin)) exit(0);
    if (!strchr(s, '\n')) { int c; while ((c = getchar()) != '\n' && c != EOF); }
    s[strcspn(s, "\n")] = '\0';
}
/* read a number that is 0 or more */
int readInt(const char *msg) {
    char s[20]; int n;
    while (1) {
        readText(msg, s, sizeof s);
        if (sscanf(s, "%d", &n) == 1 && n >= 0) return n;
        printf("Enter a valid number!\n");
    }
}

/* orders: newest on top (stack), pending ones also in a queue */
struct Order {
    int id, itemId, qty, served, points;    /* points = change in loyalty points */
    float total, profit;
    char phone[15], pay[10];
    struct Order *next;                     /* stack link (undo) */
    struct Order *qnext;                    /* queue link */
};

struct Order *top = NULL;                   /* newest order */
struct Order *front = NULL, *rear = NULL;   /* pending orders */

/* used before they are written */
struct Item *findItem(int id);
void saveData();
void saveOrders();


/* PERSON 3: customer (HASH TABLE), discount, undo (STACK), report (BUBBLE SORT) */
#define SIZE 10

struct Customer {
    char phone[15], name[30];
    int points;
    struct Customer *next;
};
struct Customer *table[SIZE];

int hashKey(const char *s) {
    int sum = 0;
    while (*s) sum += (unsigned char)*s++;
    return sum % SIZE;
}

struct Customer *findCustomer(const char *phone) {
    for (struct Customer *c = table[hashKey(phone)]; c; c = c->next)
        if (!strcmp(c->phone, phone)) return c;
    return NULL;
}

void insertCustomer(struct Customer data) {
    struct Customer *c = malloc(sizeof *c);
    *c = data;
    int k = hashKey(c->phone);
    c->next = table[k];                     /* chaining */
    table[k] = c;
}

void saveCustomers() {
    FILE *f = fopen("s_customers.dat", "wb");
    if (!f) return;
    for (int i = 0; i < SIZE; i++)
        for (struct Customer *c = table[i]; c; c = c->next)
            fwrite(c, sizeof *c, 1, f);
    fclose(f);
}

void loadCustomers() {
    struct Customer c;
    FILE *f = fopen("s_customers.dat", "rb");
    if (!f) return;
    while (fread(&c, sizeof c, 1, f) == 1) insertCustomer(c);
    fclose(f);
}

struct Customer *addCustomer(const char *phone) {
    struct Customer *c = findCustomer(phone);
    if (c) return c;
    struct Customer n = {0};
    strcpy(n.phone, phone);
    readText("Customer name: ", n.name, sizeof n.name);
    insertCustomer(n);
    saveCustomers();
    return findCustomer(phone);
}

float getDiscount(struct Customer *c, float bill, int *used) {
    float d = 0;
    char code[20];
    readText("Coupon (Enter to skip): ", code, sizeof code);
    if (!strcmp(code, "CAFE10")) d = bill * 0.10;
    if (c->points > 0 && readInt("Use points? 1.Yes 0.No: ") == 1) {
        int p = c->points;
        if (p > bill - d) p = bill - d;
        d += p;
        *used = -p;
    }
    return d;
}

void customerInfo() {
    char phone[15];
    readText("Phone: ", phone, sizeof phone);
    struct Customer *c = findCustomer(phone);
    if (!c) { printf("Customer not found!\n"); return; }
    printf("Name: %s\nPoints: %d\nOrders:\n", c->name, c->points);
    for (struct Order *o = top; o; o = o->next)
        if (!strcmp(o->phone, phone))
            printf("  #%d  %.0f Tk\n", o->id, o->total);
}

void undoOrder() {                          /* pop the newest order */
    struct Order *o = top;
    if (!o || o->served) { printf("No pending order to undo.\n"); return; }

    /* remove it from the queue also */
    struct Order *prev = NULL, *q = front;
    while (q != o) { prev = q; q = q->qnext; }
    if (prev) prev->qnext = o->qnext;
    else front = o->qnext;
    if (rear == o) rear = prev;

    struct Item *m = findItem(o->itemId);
    if (m) { m->stock += o->qty; m->sold -= o->qty; }
    struct Customer *c = findCustomer(o->phone);
    if (c) c->points -= o->points;

    top = o->next;
    printf("Order #%d cancelled.\n", o->id);
    free(o);
    saveOrders();
    saveData();
    saveCustomers();
}

void report() {
    int orders = 0, n = 0;
    float sales = 0, profit = 0;
    for (struct Order *o = top; o; o = o->next) {
        orders++;
        sales += o->total;
        profit += o->profit;
    }
    printf("Orders: %d\nSales: %.0f Tk\nProfit: %.0f Tk\n", orders, sales, profit);

    struct Item *a[100], *t;
    for (struct Item *m = menu; m && n < 100; m = m->next) a[n++] = m;
    for (int i = 0; i < n - 1; i++)         /* bubble sort by sold */
        for (int j = 0; j < n - 1 - i; j++)
            if (a[j]->sold < a[j + 1]->sold) { t = a[j]; a[j] = a[j + 1]; a[j + 1] = t; }

    if (n && a[0]->sold) printf("Best seller: %s\n", a[0]->name);
    printf("\nItem            Sold  Stock\n");
    for (int i = 0; i < n; i++)
        printf("%-15s %4d  %5d %s\n", a[i]->name, a[i]->sold, a[i]->stock,
               a[i]->stock <= 5 ? "(low)" : "");
}


/* PERSON 2: search (BST), order (QUEUE), bill and payment */

struct Node {                               /* BST node */
    struct Item *item;
    struct Node *left, *right;
};

struct Node *insert(struct Node *root, struct Item *it) {
    if (!root) {
        root = malloc(sizeof *root);
        root->item = it;
        root->left = root->right = NULL;
    } else if (it->id < root->item->id)
        root->left = insert(root->left, it);
    else
        root->right = insert(root->right, it);
    return root;
}

void freeTree(struct Node *r) {
    if (!r) return;
    freeTree(r->left);
    freeTree(r->right);
    free(r);
}

struct Node *buildTree() {
    struct Node *root = NULL;
    for (struct Item *m = menu; m; m = m->next) root = insert(root, m);
    return root;
}

struct Item *findItem(int id) {             /* BST search */
    struct Node *root = buildTree(), *n = root;
    while (n && n->item->id != id)
        n = id < n->item->id ? n->left : n->right;
    struct Item *it = n ? n->item : NULL;
    freeTree(root);
    return it;
}

void printItem(struct Item *m) {
    printf("%-5d %-15s %-10s %7.0f Tk  stock: %d\n",
           m->id, m->name, m->category, m->price, m->stock);
}

void inorder(struct Node *r) {              /* sorted by ID */
    if (!r) return;
    inorder(r->left);
    printItem(r->item);
    inorder(r->right);
}

void showMenu() {
    struct Node *root = buildTree();
    inorder(root);
    freeTree(root);
}

void searchItem() {
    struct Item *m = findItem(readInt("ID: "));
    if (m) printItem(m);
    else printf("Not found!\n");
}

void filterCategory() {
    char c[20];
    int found = 0;
    readText("Category: ", c, sizeof c);
    for (struct Item *m = menu; m; m = m->next)
        if (!strcmp(m->category, c)) { printItem(m); found = 1; }
    if (!found) printf("No item found!\n");
}

void enqueue(struct Order *o) {
    o->qnext = NULL;
    if (rear) rear->qnext = o;
    else front = o;
    rear = o;
}

void addOrder(struct Order data) {          /* push to stack, add to queue */
    struct Order *o = malloc(sizeof *o);
    *o = data;
    o->next = top;
    top = o;
    if (!o->served) enqueue(o);
}

void saveRec(struct Order *o, FILE *f) {    /* oldest order saved first */
    if (!o) return;
    saveRec(o->next, f);
    fwrite(o, sizeof *o, 1, f);
}

void saveOrders() {
    FILE *f = fopen("s_orders.dat", "wb");
    if (!f) return;
    saveRec(top, f);
    fclose(f);
}

void loadOrders() {
    struct Order o;
    FILE *f = fopen("s_orders.dat", "rb");
    if (!f) return;
    while (fread(&o, sizeof o, 1, f) == 1) addOrder(o);
    fclose(f);
}

void placeOrder(const char *myPhone) {
    struct Order o = {0};
    showMenu();
    struct Item *m = findItem(readInt("Item ID: "));
    if (!m) { printf("Not found!\n"); return; }
    o.qty = readInt("Quantity: ");
    if (o.qty < 1 || o.qty > m->stock) { printf("Not enough stock!\n"); return; }

    if (myPhone) strcpy(o.phone, myPhone);
    else readText("Customer phone: ", o.phone, sizeof o.phone);
    struct Customer *c = addCustomer(o.phone);

    float bill = m->price * o.qty;
    float discount = getDiscount(c, bill, &o.points);
    o.total = bill - discount;
    o.profit = o.total - m->cost * o.qty;
    int earned = o.total / 100;             /* 1 point per 100 Tk */
    c->points += o.points + earned;
    o.points += earned;

    int p = readInt("Payment 1.Cash 2.Card 3.Mobile: ");
    strcpy(o.pay, p == 2 ? "card" : p == 3 ? "mobile" : "cash");
    o.id = top ? top->id + 1 : 1;
    o.itemId = m->id;
    m->stock -= o.qty;
    m->sold += o.qty;

    addOrder(o);
    saveOrders();
    saveData();
    saveCustomers();
    printf("\n------ BILL #%d ------\n%s x %d = %.0f\nDiscount: %.0f\nTotal: %.0f Tk (%s)\n",
           o.id, m->name, o.qty, bill, discount, o.total, o.pay);
}

void serveOrder() {                         /* dequeue */
    if (!front) { printf("No pending order.\n"); return; }
    struct Order *o = front;
    front = o->qnext;
    if (!front) rear = NULL;
    o->served = 1;
    saveOrders();
    printf("Order #%d served.\n", o->id);
}


/* PERSON 1: login, register, menu add/delete/update (LINKED LIST), file */

void addUserNode(struct User u) {           /* insert at head */
    struct User *n = malloc(sizeof *n);
    *n = u;
    n->next = users;
    users = n;
}

void addItemNode(struct Item it) {          /* insert at end */
    struct Item *n = malloc(sizeof *n), **p = &menu;
    *n = it;
    n->next = NULL;
    while (*p) p = &(*p)->next;
    *p = n;
}

void saveData() {
    FILE *f = fopen("s_users.dat", "wb");
    if (f) {
        for (struct User *u = users; u; u = u->next) fwrite(u, sizeof *u, 1, f);
        fclose(f);
    }
    f = fopen("s_menu.dat", "wb");
    if (f) {
        for (struct Item *m = menu; m; m = m->next) fwrite(m, sizeof *m, 1, f);
        fclose(f);
    }
}

void loadData() {
    struct User u;
    struct Item it;
    FILE *f = fopen("s_users.dat", "rb");
    if (f) {
        while (fread(&u, sizeof u, 1, f) == 1) addUserNode(u);
        fclose(f);
    }
    f = fopen("s_menu.dat", "rb");
    if (f) {
        while (fread(&it, sizeof it, 1, f) == 1) addItemNode(it);
        fclose(f);
    }
    if (!users) {                           /* first run: default data */
        struct User a = {"admin", "admin123", "admin", "", NULL};
        struct Item d[] = {
            {101, 20, 0, "Espresso", "Coffee", 120, 40, NULL},
            {102, 20, 0, "Cappuccino", "Coffee", 180, 70, NULL},
            {201, 40, 0, "Milk Tea", "Tea", 40, 15, NULL},
            {301, 15, 0, "Burger", "Snack", 220, 130, NULL},
            {302, 3, 0, "Sandwich", "Snack", 120, 60, NULL}
        };
        addUserNode(a);
        for (int i = 0; i < 5; i++) addItemNode(d[i]);
        saveData();
    }
}

struct User *findUser(const char *name) {
    for (struct User *u = users; u; u = u->next)
        if (!strcmp(u->name, name)) return u;
    return NULL;
}

void registerUser(const char *role) {
    struct User u = {0};
    readText("Username: ", u.name, sizeof u.name);
    if (!u.name[0] || findUser(u.name)) { printf("Username not available!\n"); return; }
    readText("Password: ", u.pass, sizeof u.pass);
    strcpy(u.role, role);
    if (!strcmp(role, "customer")) {
        readText("Phone: ", u.phone, sizeof u.phone);
        addCustomer(u.phone);
    }
    addUserNode(u);
    saveData();
    printf("Registration done.\n");
}

struct User *login() {
    char n[20], p[20];
    readText("Username: ", n, sizeof n);
    readText("Password: ", p, sizeof p);
    struct User *u = findUser(n);
    if (u && !strcmp(u->pass, p)) return u;
    printf("Wrong username or password!\n");
    return NULL;
}

void addItem() {
    struct Item it = {0};
    it.id = readInt("ID: ");
    if (findItem(it.id)) { printf("ID already exists!\n"); return; }
    readText("Name: ", it.name, sizeof it.name);
    readText("Category: ", it.category, sizeof it.category);
    it.price = readInt("Price: ");
    it.cost = readInt("Making cost: ");
    it.stock = readInt("Stock: ");
    addItemNode(it);
    saveData();
    printf("Item added.\n");
}

void deleteItem() {
    int id = readInt("ID to delete: ");
    struct Item **p = &menu;
    while (*p && (*p)->id != id) p = &(*p)->next;
    if (!*p) { printf("Not found!\n"); return; }
    struct Item *dead = *p;
    *p = dead->next;
    free(dead);
    saveData();
    printf("Item deleted.\n");
}

void updateItem() {
    struct Item *m = findItem(readInt("ID to update: "));
    if (!m) { printf("Not found!\n"); return; }
    m->price = readInt("New price: ");
    m->stock = readInt("New stock: ");
    saveData();
    printf("Item updated.\n");
}


int main() {
    loadData();
    loadCustomers();
    loadOrders();

    while (1) {
        printf("\n=== CAFE ===\n1.Login 2.Register 0.Exit\n");
        int ch = readInt("Choice: ");
        if (ch == 0) break;
        if (ch == 2) { registerUser("customer"); continue; }
        if (ch != 1) continue;

        struct User *u = login();
        if (!u) continue;
        int admin = !strcmp(u->role, "admin");
        int customer = !strcmp(u->role, "customer");

        while (1) {
            printf("\n--- %s MENU ---\n", u->role);
            printf("1.Show menu 2.Search 3.Category 4.Place order 0.Logout\n");
            if (!customer)
                printf("5.Serve order 6.Undo order 7.Customer info\n");
            if (admin)
                printf("8.Add item 9.Delete item 10.Update item 11.Report 12.Add staff\n");
            ch = readInt("Choice: ");
            if (ch == 0) break;
            if ((customer && ch > 4) || (!admin && ch > 7)) {
                printf("Not allowed!\n");
                continue;
            }
            switch (ch) {
                case 1:  showMenu(); break;
                case 2:  searchItem(); break;
                case 3:  filterCategory(); break;
                case 4:  placeOrder(customer ? u->phone : NULL); break;
                case 5:  serveOrder(); break;
                case 6:  undoOrder(); break;
                case 7:  customerInfo(); break;
                case 8:  addItem(); break;
                case 9:  deleteItem(); break;
                case 10: updateItem(); break;
                case 11: report(); break;
                case 12: registerUser("staff"); break;
                default: printf("Wrong choice!\n");
            }
        }
    }
    return 0;
}
