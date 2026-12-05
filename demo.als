// ALS demonstration program — Ayesha, Laiba, Sibgha
// Exercises: functions, arrays, while, if/else, switch, for, do-while

print("AYESHA-LAIBA-SIBGHA (ALS)");

func int square(int x) {
    return x * x;
}

int n = 5;
int arr[5] = {1, 2, 3, 4, 5};
int sum = 0;
int i = 0;

while (i < n) {
    sum = sum + arr[i];
    i = i + 1;
}

print("Sum =", sum);

if (sum > 10) {
    print("Big");
} else {
    print("Small");
}

switch (sum) {
    case 15:
        print("fifteen");
        break;
    default:
        print("other");
}

for (int j = 0; j < 3; j = j + 1) {
    print(square(j));
}

int k = 0;
do {
    k = k + 1;
} while (k < 3);
print("k =", k);
