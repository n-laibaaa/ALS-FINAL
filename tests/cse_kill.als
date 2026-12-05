// CSE must NOT reuse c*2 after c changes
int c = 3;
int x = c * 2;
c = 10;
int y = c * 2;
print(x);
print(y);
