# ALS – A Custom Programming Language & Compiler

**Compiler Construction | CS 4031**

ALS (Ayesha, Laiba, Sibgha) is a custom-designed programming language developed as a Compiler Construction semester project. The project implements a complete compiler pipeline that translates ALS source programs into instructions for a custom ALS Virtual Machine (AVM).

The compiler is implemented in C, while a Python-based simulator executes the generated target instructions.

---

## Project Overview

The primary objective of ALS is to demonstrate the practical implementation of compiler construction concepts, from lexical analysis to target code generation.

The compiler processes source code through the following stages:

1. Language Specification and Grammar Design
2. Lexical Analysis
3. Syntax Analysis
4. Syntax-Directed Translation and Semantic Analysis
5. Intermediate Code Generation
6. Code Optimization
7. Target Code Generation

## Compiler Architecture

```text
             ALS Source Code
                 demo.als
                    |
                    v
          +-------------------+
          | Lexical Analysis  |
          |     lexer.c       |
          +-------------------+
                    |
                    v
          +-------------------+
          | Syntax Analysis   |
          |     parser.c      |
          +-------------------+
                    |
                    v
          +-------------------+
          | Semantic Analysis |
          |    semantic.c     |
          +-------------------+
                    |
                    v
          +-------------------+
          | Intermediate Code |
          |      tac.c        |
          +-------------------+
                    |
                    v
          +-------------------+
          | Code Optimization |
          |   optimize.c      |
          +-------------------+
                    |
                    v
          +-------------------+
          | Target Code Gen.  |
          |    codegen.c      |
          +-------------------+
                    |
                    v
             AVM Instructions
                    |
                    v
          +-------------------+
          | AVM Python        |
          | Simulator         |
          +-------------------+
                    |
                    v
              Program Output
```

## Compiler Phases

### 1. Language Specification and Grammar Design

ALS defines its own programming syntax, keywords, data types, operators and programming constructs.

The language supports:
- Variable declarations and assignments
- Integer, float, character, string and Boolean data types
- Arithmetic, relational and logical operations
- Conditional statements
- Switch-case structures
- For, while and do-while loops
- Function declarations and calls
- Arrays
- Input and output operations

### 2. Lexical Analysis – `lexer.c`

The lexical analyzer reads source code and converts it into tokens.

It recognizes:
- Keywords and identifiers
- Integer and floating-point literals
- String and character literals
- Arithmetic and relational operators
- Assignment operators
- Delimiters and punctuation
- Comments

### 3. Syntax Analysis – `parser.c`

The parser checks whether the token sequence follows the grammar rules of ALS.

It uses a Recursive Descent Parsing approach and constructs an Abstract Syntax Tree (AST).

Supported constructs include declarations, expressions, conditions, loops, functions, arrays and switch-case statements.

### 4. Syntax-Directed Translation and Semantic Analysis – `semantic.c`

This phase validates the meaning and correctness of the program.

Implemented functionality includes:
- Symbol table management
- Scope management
- Type checking
- Variable declaration validation
- Undeclared and redeclared variable detection
- Function argument and return-type validation
- Array access validation

### 5. Intermediate Code Generation – `tac.c`

The compiler converts the Abstract Syntax Tree into Three-Address Code (TAC).

TAC represents program operations using simple instructions and temporary variables, making the program easier to optimize and translate into target instructions.

### 6. Code Optimization – `optimize.c`

The optimizer improves the generated intermediate code.

Implemented optimization techniques:

- Constant Folding
- Constant Propagation
- Copy Propagation
- Common Subexpression Elimination
- Dead Code Elimination

The project also includes basic block identification and printing.

### 7. Target Code Generation – `codegen.c`

The target code generator translates the optimized intermediate representation into instructions for the custom ALS Virtual Machine (AVM).

The generated instructions can be executed through the Python-based AVM simulator.

---

## Project Structure

```text
ALS-FINAL/
│
├── main.c                 # Main compiler entry point
├── als.h                  # Shared structures and declarations
│
├── lexer.c                # Lexical Analysis
├── parser.c               # Syntax Analysis and AST
├── semantic.c             # Semantic Analysis
├── tac.c                  # Intermediate Code Generation
├── optimize.c             # Code Optimization
├── codegen.c              # Target Code Generation
│
├── Makefile               # Build configuration
├── demo.als               # Main demonstration program
├── CHANGES.md              # Bug fixes and implementation notes
│
├── tests/
│   ├── demo.als
│   ├── loops_switch.als
│   ├── io_arrays.als
│   ├── globals_call.als
│   ├── shadowing.als
│   ├── params_recursion.als
│   ├── opt_fold.als
│   ├── cse_kill.als
│   ├── run_tests.sh
│   └── expected output files
│
└── tools/
    └── avm_sim.py         # AVM instruction simulator
```

## Technologies Used

| Technology | Purpose |
|---|---|
| C | Compiler implementation |
| GCC | C compiler |
| Make | Build automation |
| Python 3 | AVM instruction simulator |
| Ubuntu / Linux | Development environment |

## Installation and Setup

### Prerequisites

Make sure the following tools are installed:

- GCC
- Make
- Python 3

On Ubuntu, install them using:

```bash
sudo apt update
sudo apt install build-essential python3
```

### Clone the Repository

```bash
git clone YOUR_REPOSITORY_URL
```

Navigate into the project directory:

```bash
cd ALS-FINAL
```

### Build the Compiler

Compile the project using:

```bash
make
```

This generates the executable named `als`.

To remove previous build files and rebuild:

```bash
make clean
make
```

## Running the Compiler

The compiler supports different command-line options for displaying individual compilation stages.

### Display Tokens

```bash
./als demo.als --tokens
```

Displays the tokens generated during lexical analysis.

### Display Abstract Syntax Tree

```bash
./als demo.als --ast
```

Displays the AST generated during syntax analysis.

### Display Intermediate Code

```bash
./als demo.als --ir
```

Displays the generated Three-Address Code before optimization.

### Display Optimized Code

```bash
./als demo.als --opt
```

Displays the intermediate code before and after optimization.

### Compare Optimized and Unoptimized Code

```bash
./als demo.als --noopt --ir
```

This allows comparison of the original intermediate code with the optimized version.

### Display Basic Blocks

```bash
./als demo.als --blocks
```

Displays the identified basic blocks.

### Display Target Instructions

```bash
./als demo.als --asm
```

Generates and displays AVM target instructions.

### Display All Compiler Stages

```bash
./als demo.als --all
```

Displays the major compiler outputs in one execution.

## Executing the Generated Program

To execute the generated AVM instructions using the Python simulator:

```bash
./als demo.als --asm | python3 tools/avm_sim.py
```

The simulator executes the generated target instructions and displays the program output.

## Testing

The project includes multiple test programs covering different language constructs and compiler functionality.

Run the complete test suite using:

```bash
make test
```

The test script:
- Runs the available ALS test programs.
- Executes programs with optimization enabled and disabled.
- Compares both execution outputs.
- Checks expected outputs where available.

This helps verify that optimization does not change program behavior for the included test cases.

## Sample Program

The following example demonstrates several ALS language constructs:

```c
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
```

### Expected Output

```text
AYESHA-LAIBA-SIBGHA (ALS)
Sum =
15
Big
fifteen
0
1
4
k =
3
```

## Current Implementation Scope

The project implements the main compiler pipeline and several optimization techniques.

Some advanced topics from the complete Compiler Construction syllabus remain outside the current implementation, including:

- Formal BNF and Chomsky classification documentation
- FIRST and FOLLOW set construction
- LL(1), LR(0), SLR(1), CLR(1) and LALR(1) parsing table construction
- DAG construction
- SDD and SDT demonstrations
- Complete control-flow graph edge construction
- Loop, global and machine-dependent optimization
- Register allocation and instruction cost calculation

These topics are documented as remaining work in `CHANGES.md`.

## Project Team

**ALS – Ayesha, Laiba, Sibgha**

Compiler Construction 

---

*Developed as an academic Compiler Construction semester project to demonstrate the design and implementation of a custom programming language and its compiler.*
