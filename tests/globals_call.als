// a call may modify a global, so propagation must not cross it
int g = 5;
func void bump() { g = g + 1; }
int before = g;
bump();
print(before);
print(g);
