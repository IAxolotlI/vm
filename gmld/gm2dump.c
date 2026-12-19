#include "gmld_toolset.h"
#include "gmld_defs.h"

#include "format.h" 
#include "logger.h"
#include "gminit.c"
#include "gm.c"
#include "memory.c"

#include <string.h>
#include <stdio.h>

static void print_gmf(GmFile*file)
{
	GmSection*parsed=file->sections;
	size_t sc=file->seccount;
	LOG_INFO("%zu sections found:", sc);
	for(size_t i=0; i<sc; i++)
	{
		LOG_INFO("section #%zu \"%s\"", parsed[i].infile_index, parsed[i].sname);
		switch(parsed[i].stype)
		{
			case(GMLD_SYMTAB):
			{
				for(size_t i1=0; i1<parsed[i].entries_count; i1++)
					LOG_INFO("symbol \"%s\" for section #%zu \"%s\"", parsed[i].data.symbols[i1].name, parsed[i].data.symbols[i1].target->infile_index, parsed[i].data.symbols[i1].target->sname);
					//LOG_INFO("symbol \"%s\" for section \"%s\"", parsed[i].data.symbols[i1].name, "asdd");
				break;
			}
			case(GMLD_RELOCTAB):
			{
				for(size_t i1=0; i1<parsed[i].entries_count; i1++)
					LOG_INFO("relocation for \"%s\" in section \"%s\"", parsed[i].data.relocations[i1].requested_symbol, parsed[i].data.relocations[i1].target->sname);
				break;
			}
			default:
			{
				uint8_t*printhead=parsed[i].data.raw;
				for(size_t i1=0; i1<parsed[i].length; i1+=4)
				{
					LOG_INFO("%2x %2x %2x %2x",
							*printhead,
							(i1+1<parsed[i].length ? printhead[1] : 0),
							(i1+2<parsed[i].length ? printhead[2] : 0),
							(i1+3<parsed[i].length ? printhead[3] : 0)
						   );
					printhead+=4;
				}
			}
		}
		LOG_INFO("\n");
	}
}

int main(int argc, char**argv)
{
	LOGGER_EXEC_NAME=argv[0];
	LOGGER_STATE_MODIFY(LOGGER_ENABLE_INFO|LOGGER_ENABLE_ERRORS|LOGGER_ENABLE_DEBUG|LOGGER_POSIX);
	if(argc<2)
		LOG_ERROR("no args");
	Vm vv;
	vm_init(&vv, 1024<<5, 1024);
	uint8_t*prog=load_program_from_file(&vv, argv[1]);
	if(!prog) { printf("unsuccessful code loading\n"); return 1;}
	size_t newlen=vv.data_len;
	if(!gmld_check_format(prog, newlen))
	{
		LOG_ERROR("wrong gm2 format");
		return 1;
	}
	GmFile file;
	if(!gmld_parse_full(prog, &file))
	{
		LOG_ERROR("unsuccesfull parse");
		return 1;
	}
	print_gmf(&file);
	vm_destroy(&vv);
	return 0;
}
