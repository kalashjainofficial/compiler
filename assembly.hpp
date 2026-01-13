#ifndef __ASSEMBLY_H
#define __ASSEMBLY_H

#include <iostream>
#include <sstream>
#include <fstream>
#include <string>
#include "lexer.hpp"
#include "parser.hpp"

using namespace std;

// This class is responsible for turning the AST into some very basic x86-ish assembly.
// It's intentionally simple (and a bit rough) since this started as a learning project.
class Generator
{
public:
    Generator(AST_NODE *rootNode, const string &outName)
    : AST_ROOT(rootNode)

    {
        assemblyfile.open(outName + ".asm");
        if (!assemblyfile.is_open())
        {
            cerr << "[!] Failed to open output file: " << outName << ".asm\n";
            exit(1); 
        }
    }

    void generate()
    {
        // Data + text for 8-bit
        sectionData << "section .data\n\n";
        sectionText << "section .text\n\nglobal _start\n_start:\n";

        // all the statements
        for (AST_NODE *currentNode : AST_ROOT->SUB_STATEMENTS)
        {
            switch (currentNode->TYPE)
            {
            case NODE_DECL:
            {
                // int a;  -->  a db 0
                string varName = *(currentNode->RIGHT->VALUE);
                sectionData << varName << " db 0\n";
                break;
            }

            case NODE_ASSIGN:
            {
                // a = 123;
                string varname = *(currentNode->LEFT->VALUE);
                generateexpression(currentNode->RIGHT); // leaves result in AL
                sectionText << "    mov [" << varname << "], al\n";
                break;
            }

            case NODE_IF:
            {
                // if (cond) { ... }
                // LEFT = condition, RIGHT = block
                string endLabel = newLabel("endif");

                generatecondition(currentNode->LEFT);
                sectionText << "    jne " << endLabel << "\n"; // jump if condition is false

                // Emit statements inside the if block
                for (AST_NODE *stmt : currentNode->RIGHT->SUB_STATEMENTS)
                {
                    switch (stmt->TYPE)
                    {
                    case NODE_ASSIGN:
                    {
                        string varName = *(stmt->LEFT->VALUE);
                        generateexpression(stmt->RIGHT);
                        sectionText << "    mov [" << varName << "], al\n";
                        break;
                    }

                    case NODE_DECL:
                    {
                        // Decls inside blocks are weird, but let’s allow them anyway
                        string varName = *(stmt->RIGHT->VALUE);
                        sectionData << varName << " db 0\n";
                        break;
                    }

                    default:
                        sectionText << "    ; [!]Unhandled statement inside if-block\n";
                        break;
                    }
                }

                sectionText << endLabel << ":\n";
                break;
            }

            default:
                sectionText << "    ; [!] Unhandled top-level AST node\n";
                break;
            }
        }

        // Program exit (Linux x86-64 syscall, used as a stub)
        sectionText << "\n    ; exit(0)\n";
        sectionText << "    mov eax, 60\n";
        sectionText << "    xor edi, edi\n";
        sectionText << "    syscall\n";

        writeSections();
    }

private:
    stringstream sectionData;
    stringstream sectionText;

    AST_NODE *AST_ROOT; // root of the parsed AST
    ofstream assemblyfile;

    
    // Dump both sections into the output file
    void writeSections()
    {
        assemblyfile << sectionData.str() << "\n";
        assemblyfile << sectionText.str();
        assemblyfile.close();
    }
    
    // Create a semi-unique label name
    int labelCounter = 0; // used for generating unique labels
    string newLabel(const string &base)
    {
        // Not thread-safe or fancy, but good enough
        return base + "_" + to_string(labelCounter++);
    }

    // Load a value into an 8-bit register (usually AL or BL)
    void loadIntoreg(AST_NODE *node, const string &reg)
    {
        switch (node->TYPE)
        {
        case NODE_INT:
            sectionText << "    mov " << reg << ", " << *(node->VALUE) << "\n";
            break;

        case NODE_ID:
            sectionText << "    mov " << reg << ", [" << *(node->VALUE) << "]\n";
            break;

        default:
            sectionText << "    ; [!] Unsupported node type for register load\n";
            break;
        }
    }

    // Generate an expression into AL (8-bit)
    // Supports INT, ID, PLUS, MINUS, DOUBLE_EQUALS
    void generateexpression(AST_NODE *expr)
    {
        switch (expr->TYPE)
        {
        case NODE_INT:
        case NODE_ID:
            loadIntoreg(expr, "al");
            break;

        case NODE_PLUS:
        {
            // al = left + right
            loadIntoreg(expr->LEFT, "al");
            loadIntoreg(expr->RIGHT, "bl");
            sectionText << "    add al, bl\n";
            break;
        }

        case NODE_MINUS:
        {
            // al = left - right
            loadIntoreg(expr->LEFT, "al");
            loadIntoreg(expr->RIGHT, "bl");
            sectionText << "    sub al, bl\n";
            break;
        }

        case NODE_DOUBLE_EQUALS:
        {
            // al = (left == right) ? 1 : 0
            string doneLabel = newLabel("cmp_done");

            loadIntoreg(expr->LEFT, "al");
            loadIntoreg(expr->RIGHT, "bl");
            sectionText << "    cmp al, bl\n";

            // default to false
            sectionText << "    mov al, 0\n";
            sectionText << "    jne " << doneLabel << "\n";
            sectionText << "    mov al, 1\n";
            sectionText << doneLabel << ":\n";
            break;
        }

        default:
            // Fallback so we don’t totally crash codegen
            sectionText << "    ; [!] Unknown expression node, trying best effort\n";
            loadIntoreg(expr, "al");
            break;
        }
    }

    // Generate condition code for IF statements
    // DOUBLE_EQUALS gets special handling, everything else is treated as truthy/non-zero
    void generatecondition(AST_NODE *cond)
    {
        if (cond->TYPE == NODE_DOUBLE_EQUALS)
        {
            loadIntoreg(cond->LEFT, "al");
            loadIntoreg(cond->RIGHT, "bl");
            sectionText << "    cmp al, bl\n"; // ZF set if equal
        }
        else
        {
            generateexpression(cond);        // AL = value
            sectionText << "    cmp al, 0\n"; // zero = false
            // Note to self: this logic could be cleaner later
        }
    }
};

#endif