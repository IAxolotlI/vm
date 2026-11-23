#ifndef GMLD_TOOLS_H
#define GMLD_TOOLS_H

#include "gmld_defs.h"
#include "format.h"

//typedef uint8_t* GmFileRaw;


struct GmSymbol;
struct GmRelocation;

typedef struct 
{
	SectionType stype;
	SectionFlags sflags;

	size_t infile_index; //could be left undefined when appending a new section
 
	size_t length; //used for raw bytes

	size_t entries_count; //used for table types

	union GmSectionData
	{
		uint8_t*raw;
		struct GmSymbol*symbols;
		struct GmRelocation*relocations;
	} data;
	//uint8_t* data;
	char* sname;
} GmSection; //high level structure used for interfacting with gmld

typedef struct
{
	SymSemantics ssem;
	SymType stype;

	const GmSection*target;

	size_t offset;
	size_t size;
	size_t syminfo; 
	
	const char* name;
	//const uint8_t* data;
	//symbol is just a reference
} GmSymbol;

typedef struct
{
	SymSemantics reqs;

	const GmSection*target;
	const char*requested_symbol;

	size_t offset;
} GmRelocation;


typedef struct
{
	uint8_t header[GM_HEADER_SIZE];
	size_t seccount;
	GmSection*sections;
} GmFile;

//some of the following funcitons will probably get moved into .c and made static

uint8_t*gmld_update_abi(const uint8_t*file, size_t*reslength); //for testing

bool gmld_check_format(const uint8_t*file, size_t buflen); //check if it's a valid gm2 file

GmSection* gmld_parse_sections(const uint8_t* file, size_t*seccount);
bool gmld_parse_symtab(GmSection*symtab);
bool gmld_parse_reloctab(GmSection*reloctab);

bool gmld_parse_full(const uint8_t* file, GmFile*result);
uint8_t* gmld_collect_file(const GmFile* source, size_t*ressize);

bool gmld_add_section(GmFile* target, const GmSection*section); //file gets modified
bool gmld_mark_symbol(GmSection* symtab, const GmSymbol*symbol);
bool gmld_mark_relocation(GmSection* reloctab, const GmRelocation*reloc);

bool gmld_strip_section(GmFile* target, size_t id);

bool gmld_has_symbol(const GmSection*symtab, const char*name);
bool gmld_relocate(GmRelocation*target, GmFile*file);

bool gmld_dynamic_link(GmFile*target, const GmFile*library); //distant future

#endif
