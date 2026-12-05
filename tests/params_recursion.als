func int add(int a, int b) { int s = a + b; return s; }
func int sub(int a, int b) { return a - b; }
func int fact(int n) {
    if (n <= 1) { return 1; }
    return n * fact(n - 1);
}
func int fib(int n) {
    if (n < 2) { return n; }
    return fib(n - 1) + fib(n - 2);
}
func void hello(string who) { print("hi", who); }
print(add(2, 3));
print(sub(10, 4));
print(fact(5));
print(fib(10));
hello("ali");
