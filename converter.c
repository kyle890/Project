/*
 * converter.c - Currency converter.
 *
 * The program reads one line from the keyboard (standard input):
 *     <amount> <from_currency> <to_currency>
 * Example:  100 EUR USD
 *
 * Try it:   ./converter       (then type: 100 EUR USD)
 *    or:    echo "100 EUR USD" | ./converter
 *
 * How it works: every rate says how much of that currency you get for
 * 1 EUR. To convert, we first change the amount into EUR, then from
 * EUR into the target currency.
 *
 * The result is printed as one line of JSON so the web server can use it.
 */
#include <stdio.h>
#include <string.h>

#define NUM_CURRENCIES 8
#define MAX_AMOUNT 1000000000.0  /* 1 billion */

/* Example rates (NOT live): how much of each currency equals 1 EUR.
 * codes[i] and rates[i] belong together. */
const char *codes[NUM_CURRENCIES] = {"EUR", "USD", "GBP", "JPY", "CHF", "CAD", "AUD", "INR"};
double rates[NUM_CURRENCIES]      = { 1.0,   1.10,  0.85,  160.0, 0.95,  1.50,  1.65,  90.0 };

/* Returns the position of the currency in the arrays, or -1 if not found. */
int find_currency(const char *code)
{
    int i;
    for (i = 0; i < NUM_CURRENCIES; i++) {
        if (strcmp(code, codes[i]) == 0) {
            return i;
        }
    }
    return -1;
}

/* Converts amount from currency number 'from' to currency number 'to'. */
double convert(double amount, int from, int to)
{
    double amount_in_eur = amount / rates[from];
    return amount_in_eur * rates[to];
}

int main(void)
{
    double amount;
    char from_code[10];
    char to_code[10];

    /* scanf returns how many values it read. We need all 3. */
    if (scanf("%lf %9s %9s", &amount, from_code, to_code) != 3) {
        printf("Error: input must look like: 100 EUR USD\n");
        return 1;
    }

    /* Written as "is good" so that invalid values like nan are rejected too. */
    if (!(amount >= 0 && amount <= MAX_AMOUNT)) {
        printf("Error: amount must be between 0 and 1000000000\n");
        return 1;
    }

    int from = find_currency(from_code);
    int to = find_currency(to_code);
    if (from == -1 || to == -1) {
        printf("Error: unknown currency (use EUR, USD, GBP, JPY, CHF, CAD, AUD or INR)\n");
        return 1;
    }

    double result = convert(amount, from, to);
    double rate = rates[to] / rates[from];

    printf("{\"amount\":%.2f,\"from\":\"%s\",\"to\":\"%s\",\"rate\":%.4f,\"result\":%.2f}\n",
           amount, from_code, to_code, rate, result);
    return 0;
}
