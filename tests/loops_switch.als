int i = 0;
int total = 0;
while (i < 10) {
    i = i + 1;
    if (i % 2 == 0) { continue; }
    if (i > 7) { break; }
    total = total + i;
}
print(total);
int k = 0;
do { k = k + 2; } while (k < 7);
print(k);
for (int n = 1; n <= 3; n = n + 1) {
    switch (n) {
        case 1: print("one");
        case 2: print("two"); break;
        default: print("many");
    }
}
bool ok = (1 < 2) && !(3 < 2);
print(ok == true);
char ch = 'A';
print(ch + 1);
