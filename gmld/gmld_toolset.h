#ifndef GMLD_TOOLS_H
#define GMLD_TOOLS_H

#include "gmld_defs.h"
#include "format.h"

struct GmSymbol;
struct GmRelocation;

typedef struct 
{
	struct GmSection*data;
	struct GmSecnode*next;
} GmSecNode;

typedef struct
{
	GmSecNode*head;
	GmSecNode*tail;
} GmSecList;

typedef struct 
{
	SectionType stype;
	SectionFlags sflags;

	size_t infile_index; //could be left undefined when appending a new section
 
	size_t length; //used for raw bytes

	size_t entries_count; //used for table types

	union GmSectionData
	{
		uint8_t*raw; //can not be safely freed as is points to the original file (owned by the buffer)
		struct GmSymbol*symbols; 		//both can be freed because allocated internally
		struct GmRelocation*relocations;   //owned by the section
	} data;
	// when creating a new section with raw data,
	// the creator should hold the buffer themselves
	char* sname; //allocated internally, owned by the section
} GmSection; //high level structure used for interfacting with gmld

struct GmSymbol 
{
	SymSemantics ssem;
	SymType stype;

	const GmSection*target; //not owned

	size_t offset;
	size_t size;
	size_t syminfo; 
	
	const char* name; //owned by GmSymbol
};

struct GmRelocation
{
	SymSemantics reqs;

	const GmSection*target; //not owned by GmRelocation instance
	const char*requested_symbol; //owned by instance

	size_t offset;
};


typedef struct
{
	uint8_t header[GM_HEADER_SIZE];
	size_t seccount;
	GmSection*sections; //owned by instance of GmFile
} GmFile;

typedef struct GmSymbol GmSymbol;
typedef struct GmRelocation GmRelocation;

//some of the following funcitons will probably get moved into .c and made static

uint8_t*gmld_update_abi(const uint8_t*file, size_t*reslength); //for testing

bool gmld_check_format(const uint8_t*file, size_t buflen); //check if it's a valid gm2 file

GmSection* gmld_parse_sections(const uint8_t* file, size_t*seccount);
bool gmld_parse_symtab(GmSection*symtab);
bool gmld_parse_reloctab(GmSection*reloctab);

bool gmld_parse_full(const uint8_t* file, GmFile*result);
uint8_t* gmld_collect_file(const GmFile* source, size_t*ressize);

bool gmld_add_section(GmFile* target, const GmSection*section); //file gets modified
bool gmld_mark_symbol(GmSection* symtab, const GmSection*target, const GmSymbol*symbol);
bool gmld_mark_relocation(GmSection* reloctab, const GmRelocation*reloc);

bool gmld_strip_section(GmFile* target, size_t id);

bool gmld_has_symbol(const GmSection*symtab, const char*name);
bool gmld_relocate(GmRelocation*target, GmFile*file);

bool gmld_dynamic_link(GmFile*target, const GmFile*library); //distant future

#endif
