/*
    SQLTools is a tool for Oracle database developers and DBAs.
    Copyright (C) 1997-2015 Aleksey Kochetov

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*/

#pragma once

#include "MetaDictionary/MetaSettings.h"
#include "MetaDictionary/MetaStorage.h"

#include <string>

namespace OraMetaDict {

class Dictionary;
class TextOutput;

/// Stored code (function, procedure, package, type, their bodies, Java source): the source the dictionary
/// keeps, written after CREATE OR REPLACE with the name qualified as the settings ask.
class PlsCode : public DbObject {
public:
    explicit PlsCode(Dictionary& dictionary) : DbObject(dictionary) {}

    [[nodiscard]] bool IsGrantable() const override { return true; }
    [[nodiscard]] bool IsCode() const override { return true; }
    /// Writes the CREATE OR REPLACE statement and returns the number of lines before the source. Throws
    /// std::runtime_error when the source does not start with the type of the code.
    int Write(TextOutput& out, const WriteSettings& settings) const override;

    /// The type of the code as the dictionary names it: "PROCEDURE", "PACKAGE BODY"...
    std::string m_strType;
    std::string m_strText;
};

class Function : public PlsCode {
public:
    explicit Function(Dictionary& dictionary) : PlsCode(dictionary) {}

    [[nodiscard]] const char* GetTypeStr() const override { return "FUNCTION"; }
    [[nodiscard]] const char* GetDefExt() const override { return "pls"; }
};

class Procedure : public PlsCode {
public:
    explicit Procedure(Dictionary& dictionary) : PlsCode(dictionary) {}

    [[nodiscard]] const char* GetTypeStr() const override { return "PROCEDURE"; }
    [[nodiscard]] const char* GetDefExt() const override { return "pls"; }
};

class Package : public PlsCode {
public:
    explicit Package(Dictionary& dictionary) : PlsCode(dictionary) {}

    [[nodiscard]] const char* GetTypeStr() const override { return "PACKAGE"; }
    [[nodiscard]] const char* GetDefExt() const override { return "pls"; }
};

class PackageBody : public PlsCode {
public:
    explicit PackageBody(Dictionary& dictionary) : PlsCode(dictionary) {}

    [[nodiscard]] const char* GetTypeStr() const override { return "PACKAGE BODY"; }
    [[nodiscard]] const char* GetDefExt() const override { return "plb"; }
};

class Type : public PlsCode {
public:
    explicit Type(Dictionary& dictionary) : PlsCode(dictionary) {}

    /// Writes the incomplete declaration "CREATE OR REPLACE TYPE name;" that lets the types of a schema refer
    /// to each other before they are complete; nothing for a nested table type. Throws std::runtime_error
    /// when the source does not start with "TYPE name AS" or "TYPE name IS".
    void WriteAsIncomplete(TextOutput& out, const WriteSettings& settings) const;

    [[nodiscard]] const char* GetTypeStr() const override { return "TYPE"; }
    [[nodiscard]] const char* GetDefExt() const override { return "pls"; }
};

class TypeBody : public PlsCode {
public:
    explicit TypeBody(Dictionary& dictionary) : PlsCode(dictionary) {}

    [[nodiscard]] const char* GetTypeStr() const override { return "TYPE BODY"; }
    [[nodiscard]] const char* GetDefExt() const override { return "plb"; }
};

/// A Java source: the dictionary keeps the Java code alone, which CREATE AND COMPILE JAVA SOURCE wraps.
class JavaSource : public PlsCode {
public:
    explicit JavaSource(Dictionary& dictionary) : PlsCode(dictionary) {}

    [[nodiscard]] const char* GetTypeStr() const override { return "JAVA SOURCE"; }
    [[nodiscard]] const char* GetDefExt() const override { return "java"; }
    int Write(TextOutput& out, const WriteSettings& settings) const override;
};

} // namespace OraMetaDict
