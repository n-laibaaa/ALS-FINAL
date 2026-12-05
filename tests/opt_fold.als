// folding, propagation, CSE, dead temps, float-ness
int a = 2 + 3 * 4;
int b = a;
int c = b + 1;
int x = c * 2;
int y = c * 2;
int unused = 7;
int z = x + y;
print(z);
float f = 2.0 / 4;
float g = 7 / 2;
print(f);
print(g);
print(7 / 2);
print(-7 / 2);
print(7 % 3);
