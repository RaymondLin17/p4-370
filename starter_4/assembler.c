/**
 * Project 1
 * Assembler code fragment for LC-2K
 */

#include <stdbool.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

//Every LC2K file will contain less than 1000 lines of assembly.
#define MAXLINELENGTH 1000
#define MAXLABELS 1000
#define MAXLABELLENGTH 7

typedef struct {
    char name[MAXLABELLENGTH];
    int address;
} Label;



int readAndParse(FILE *, char *, char *, char *, char *, char *);
static void checkForBlankLinesInCode(FILE *inFilePtr);
static inline int isNumber(char *);
static inline void printHexToFile(FILE *, int);
static int endsWith(char *, char *);
static int findLabel(Label *, int, char *);
static int getRegister(char *);
static int buildRType(char *, char *, char *, char *);
static int buildIType(char *, char *, char *, char *, int, Label *, int);
static int buildJType(char *, char *);
static int buildOType(char *);
static int resolveFillValue(char *, Label *, int);

int
main(int argc, char **argv)

{
    char *inFileString, *outFileString;
    FILE *inFilePtr, *outFilePtr;
    char label[MAXLINELENGTH], opcode[MAXLINELENGTH], arg0[MAXLINELENGTH],
            arg1[MAXLINELENGTH], arg2[MAXLINELENGTH];

    Label labelTable[MAXLABELS];
    int numLabels = 0;

    if (argc != 3) {
        printf("error: usage: %s <assembly-code-file> <machine-code-file>\n",
            argv[0]);
        exit(1);
    }

    inFileString = argv[1];
    outFileString = argv[2];

    if (!endsWith(inFileString, ".as") &&
        !endsWith(inFileString, ".s") &&
        !endsWith(inFileString, ".lc2k")
    ) {
        printf("warning: assembly code file does not end with .as, .s, or .lc2k\n");
    }

    if (!endsWith(outFileString, ".mc")) {
        printf("error: machine code file must end with .mc\n");
        exit(1);
    }

    inFilePtr = fopen(inFileString, "r");
    if (inFilePtr == NULL) {
        printf("error in opening %s\n", inFileString);
        exit(1);
    }

    // Check for blank lines in the middle of the code.
    checkForBlankLinesInCode(inFilePtr);

    outFilePtr = fopen(outFileString, "w");
    if (outFilePtr == NULL) {
        printf("error in opening %s\n", outFileString);
        exit(1);
    }

    int address = 0;

    while (readAndParse(inFilePtr, label, opcode, arg0, arg1, arg2)) {
        if (label[0] != '\0') {
            if (findLabel(labelTable, numLabels, label) != -1) {
                printf("error: duplicate label '%s'\n", label);
                exit(1);
            }
            strcpy(labelTable[numLabels].name, label);
            labelTable[numLabels].address = address;
            numLabels++;
        }
        address++;
    }

    for (int i = 0; i < numLabels; i++) {
        printf("label: %s, address: %d\n", labelTable[i].name, labelTable[i].address);
    }

    address = 0;
    rewind(inFilePtr);

    while (readAndParse(inFilePtr, label, opcode, arg0, arg1, arg2)) {

        int instruction;
        if (!strcmp(opcode, "add") || !strcmp(opcode, "nor")) {
            instruction = buildRType(opcode, arg0, arg1, arg2);
        } else if (!strcmp(opcode, "lw") || !strcmp(opcode, "sw") || !strcmp(opcode, "beq")) {
            instruction = buildIType(opcode, arg0, arg1, arg2, address, labelTable, numLabels);
        } else if (!strcmp(opcode, "jalr")) {
            instruction = buildJType(arg0, arg1);
        } else if(!strcmp(opcode, "halt") || !strcmp(opcode, "noop")) {
            instruction = buildOType(opcode);
        } else if (!strcmp(opcode, ".fill")) {
            instruction = resolveFillValue(arg0, labelTable, numLabels);
        } else if (!strcmp(opcode, "b")) {
            instruction = buildIType("beq", "0", "0", arg0, address, labelTable, numLabels);
        } else if (!strcmp(opcode, "jump")) {
            instruction = buildJType(arg0, "0");
        } else {
            printf("error: unrecognized opcode '%s'\n", opcode);
            exit(1);
        }
        printHexToFile(outFilePtr, instruction);
        address++;
    }

    return(0);
}

// Returns non-zero if the line contains only whitespace.
static int lineIsBlank(char *line) {
    char whitespace[4] = {'\t', '\n', '\r', ' '};
    int nonempty_line = 0;
    for(int line_idx=0; line_idx < strlen(line); ++line_idx) {
        int line_char_is_whitespace = 0;
        for(int whitespace_idx = 0; whitespace_idx < 4; ++ whitespace_idx) {
            if(line[line_idx] == whitespace[whitespace_idx]) {
                line_char_is_whitespace = 1;
                break;
            }
        }
        if(!line_char_is_whitespace) {
            nonempty_line = 1;
            break;
        }
    }
    return !nonempty_line;
}

// Exits 2 if file contains an empty line anywhere other than at the end of the file.
// Note calling this function rewinds inFilePtr.
static void checkForBlankLinesInCode(FILE *inFilePtr) {
    char line[MAXLINELENGTH];
    int blank_line_encountered = 0;
    int address_of_blank_line = 0;
    rewind(inFilePtr);

    for(int address = 0; fgets(line, MAXLINELENGTH, inFilePtr) != NULL; ++address) {
        // Check for line too long
        if (strlen(line) >= MAXLINELENGTH-1) {
            printf("error: line too long\n");
            exit(1);
        }

        // Check for blank line.
        if(lineIsBlank(line)) {
            if(!blank_line_encountered) {
                blank_line_encountered = 1;
                address_of_blank_line = address;
            }
        } else {
            if(blank_line_encountered) {
                printf("Invalid Assembly: Empty line at address %d\n", address_of_blank_line);
                exit(2);
            }
        }
    }
    rewind(inFilePtr);
}

static int findLabel(Label *labelTable, int numLabels, char *name) {
    for (int i = 0; i < numLabels; i++) {
        if (!strcmp(labelTable[i].name, name)) {
            return i;
        }
    }
    return -1;
}

static int getRegister(char *field) {
    if (!isNumber(field)) {
        printf("error: '%s' is not a valid register\n", field);
        exit(1);
    }
    int regNum = atoi(field);
    if (regNum < 0 || regNum > 7) {
        printf("error: register %d is outside of range\n", regNum);
        exit(1);
    }
    return regNum;
}

static int buildRType(char *opcode, char *arg0, char *arg1, char *arg2) {
    int regA = getRegister(arg0);
    int regB = getRegister(arg1);
    int destReg = getRegister(arg2);

    int opcodeValue;
    if (!strcmp(opcode, "add")) {
        opcodeValue = 0;
    } else {
        opcodeValue = 1;
    }
    int opcodeBits = opcodeValue << 22;
    int regABits = regA << 19;
    int regBBits = regB << 16;
    int destBits = destReg;

    int instruction = opcodeBits | regABits | regBBits | destBits;
    return instruction;
}

static int buildIType(char *opcode, char *arg0, char *arg1, char *arg2, int address, Label *labelTable, int numLabels) {
    int opcodeValue;
    if (!strcmp(opcode, "sw")) {
        opcodeValue = 3;
    } else if (!strcmp(opcode, "lw")) {
        opcodeValue = 2;
    } else {
        opcodeValue = 4;
    }

    int offset;
    int regA = getRegister(arg0);
    int regB = getRegister(arg1);
    if (!isNumber(arg2)) {
        int address1 = findLabel(labelTable, numLabels, arg2);
        if (address1 == -1) {
            printf("error: undefined label '%s'\n", arg2);
            exit(1);
        } else {
            offset = labelTable[address1].address;
            if (!strcmp(opcode, "beq")) {
                offset = offset - (address + 1);
            }
        }
    } else {
        offset = atoi(arg2);
    }

    if (offset < -32768 || offset > 32767)  {
        exit(1);
    } 

    int maskedOffset = offset & 0xFFFF;
    int opcodeBits = opcodeValue << 22;
    int regABits = regA << 19;
    int regBBits = regB << 16;

    int instruction = opcodeBits | regABits | regBBits | maskedOffset;
    return instruction;
}

static int buildJType(char *arg0, char *arg1) {
    int regA = getRegister(arg0);
    int regB = getRegister(arg1);
    int opcodeValue = 5;
    int opcodeBits = opcodeValue << 22;
    int regABits = regA << 19;
    int regBBits = regB << 16;
    int instruction = opcodeBits | regABits | regBBits;
    return instruction;
}

static int buildOType(char *opcode) {
    int opcodeValue;
    if (!strcmp(opcode, "halt")) {
        opcodeValue = 6;
    } else {
        opcodeValue = 7;
    }

    int opcodeBits = opcodeValue << 22;
    int instruction = opcodeBits;
    return instruction;
}

static int resolveFillValue(char *arg0, Label *labelTable, int numLabels) {
    int value;
    if (!isNumber(arg0)) {
        int address1;
        address1 = findLabel(labelTable, numLabels, arg0);
        if (address1 == -1) {
            printf("error: undefined label '%s'\n", arg0);
            exit(1);
        } else {
            value = labelTable[address1].address;
        }
    } else {
        value = atoi(arg0);
    }
    return value;
}

/*
* NOTE: The code defined below is not to be modifed as it is implimented correctly.
*/

/*
 * Read and parse a line of the assembly-language file.  Fields are returned
 * in label, opcode, arg0, arg1, arg2 (these strings must have memory already
 * allocated to them).
 *
 * Return values:
 *     0 if reached end of file
 *     1 if all went well
 *
 * exit(1) if line is too long.
 */
int
readAndParse(FILE *inFilePtr, char *label, char *opcode, char *arg0,
    char *arg1, char *arg2)
{
    char line[MAXLINELENGTH];
    char *ptr = line;

    /* delete prior values */
    label[0] = opcode[0] = arg0[0] = arg1[0] = arg2[0] = '\0';

    /* read the line from the assembly-language file */
    if (fgets(line, MAXLINELENGTH, inFilePtr) == NULL) {
	/* reached end of file */
        return(0);
    }

    /* check for line too long */
    if (strlen(line) == MAXLINELENGTH-1) {
	printf("error: line too long\n");
	exit(1);
    }

    // Ignore blank lines at the end of the file.
    if(lineIsBlank(line)) {
        return 0;
    }

    /* is there a label? */
    ptr = line;
    if (sscanf(ptr, "%[^\t\n ]", label)) {
	/* successfully read label; advance pointer over the label */
        ptr += strlen(label);
    }

    /*
     * Parse the rest of the line.  Would be nice to have real regular
     * expressions, but scanf will suffice.
     */
    sscanf(ptr, "%*[\t\n\r ]%[^\t\n\r ]%*[\t\n\r ]%[^\t\n\r ]%*[\t\n\r ]%[^\t\n\r ]%*[\t\n\r ]%[^\t\n\r ]",
        opcode, arg0, arg1, arg2);

    return(1);
}

static inline int
isNumber(char *string)
{
    int num;
    char c;
    return((sscanf(string, "%d%c",&num, &c)) == 1);
}


// Prints a machine code word in the proper hex format to the file
static inline void 
printHexToFile(FILE *outFilePtr, int word) {
    fprintf(outFilePtr, "0x%08X\n", word);
}

// Returns 1 if string ends with substr, 0 otherwise
static int
endsWith(char *string, char *substr) {
    size_t stringLen = strlen(string);
    size_t substrLen = strlen(substr);
    if (stringLen < substrLen) {
        return 0; // string too short
    }
    char *stringEnd = string + stringLen - substrLen;
    if (strcmp(stringEnd, substr) == 0) {
        return 1;
    }
    return 0;
}
