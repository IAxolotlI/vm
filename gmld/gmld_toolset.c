#include "gmld_defs.h"
#include "gmld_toolset.h"

#include "format.h" 
#include "logger.h"

#include <stdlib.h> 
#include <string.h>

bool gmld_check_format(const uint8_t*file, size_t buflen)
{
	for(size_t i=0; i<sizeof(GM_MAGIC); i++)
		if(file[i]!=GM_MAGIC[i])
		{
			LOG_INFO("GM_MAGIC not in the file");
			return false;
		}
	size_t*codelen=(void*)(file+16);
	if(buflen-GM_HEADER_SIZE!=(*codelen))
	{
		LOG_INFO("code length doesn't match");
		return false;
	}
	gm_sectable_header*sechead=(void*)(file+GM_HEADER_SIZE);
}

uint8_t*gmld_update_abi(const uint8_t*loaded, size_t*reslength)
{
	uint8_t header[GM_HEADER_SIZE];
	memcpy(header, loaded, sizeof(header));

	//header[4]=GM_ABI_VERSION_OVERRIDE;
	gm_put_u32(header+4, GM_ABI_VERSION_OVERRIDE);

	uint8_t*textdata=(uint8_t*)loaded+GM_HEADER_SIZE;
	
	const char secname[]=".text_test_section";

	gm_sectable_header shd=
	{
		.seccounter=1,
		.sectable_offset=GM_HEADER_SIZE+sizeof(gm_sectable_header),
		.strtable_offset=GM_HEADER_SIZE+sizeof(gm_sectable_header)+sizeof(gm_sectable_entry),
		.strtable_size=sizeof(secname)
	};
	
	gm_sectable_entry textsection=
	{
		.stype=GMLD_TEXT,
		.sflags=GMLD_EXECUTE||GMLD_ENTRY||GMLD_READ,
		.offset=shd.strtable_offset+sizeof(secname),
		.length=gm_get_u64(header+16),
		.entries=0
	};

	uint8_t*out=malloc(sizeof(header)
				+sizeof(shd)
				+sizeof(textsection)
				+shd.strtable_size
				+textsection.length);

	gm_put_u64(header+16, sizeof(shd)+sizeof(textsection)+shd.strtable_size+textsection.length);

	if(!out)
	{
		LOG_ERROR("could'n malloc output buffer");
		LOG_INFO("returning NULL");
		return NULL;
	}
	size_t outptr=0;
	memcpy(out+outptr, header, sizeof(header));
	outptr+=sizeof(header) ;
	memcpy(out+outptr, &shd, sizeof(shd));
	outptr+=sizeof(gm_sectable_header);
	memcpy(out+outptr, &textsection, sizeof(textsection));
	outptr+=sizeof(textsection);
	memcpy(out+outptr, secname, shd.strtable_size);
	outptr+=shd.strtable_size;
	memcpy(out+outptr, textdata, textsection.length);

	(*reslength)= sizeof(header)
				+sizeof(shd)
				+sizeof(textsection)
				+shd.strtable_size
				+textsection.length;

	return out;
}

GmSection*gmld_parse_sections(const uint8_t*file, size_t*seccount)
{
	uint8_t header[GM_HEADER_SIZE];
	memcpy(header, (uint8_t*)file, GM_HEADER_SIZE);
	gm_sectable_header sechead;
	memcpy(&sechead, (uint8_t*)file+GM_HEADER_SIZE, sizeof(sechead));

	gm_sectable_entry*secptr=(void*)((uint8_t*)file+sechead.sectable_offset);
	char*secnameptr=(void*)((uint8_t*)file+sechead.strtable_offset);

	GmSection*ret=malloc(sizeof(GmSection)*sechead.seccounter);
	if(!ret)
	{
		LOG_ERROR("failed to allocate return GmSection buffer");
		LOG_INFO("%zu sections claimed to be there by the header", sechead.seccounter);
		return NULL;
	}

	for(size_t i=0; i<sechead.seccounter; i++)
	{
		ret[i].stype=secptr->stype;
		ret[i].sflags=secptr->sflags;
		ret[i].length=secptr->length;
		ret[i].entries_count=secptr->entries;
		ret[i].sname=secnameptr;
		ret[i].data.raw=(uint8_t*)file+secptr->offset;
		ret[i].infile_index=i;

		secptr++;
		secnameptr+=(strlen(secnameptr)+1);
	}
	(*seccount)=sechead.seccounter;
	return ret;
}

bool gmld_parse_full(const uint8_t*file, GmFile*result)
{
	GmSection*parseattempt;
	size_t ct;
	parseattempt=gmld_parse_sections(file, &ct);
	if(!parseattempt)
	{
		LOG_INFO("sections couldn't be parsed, returning FALSE");
		return false;
	}
	result->sections=parseattempt;
	result->seccount=ct;
	memcpy(result->header, (uint8_t*)file, GM_HEADER_SIZE);
	return true;
}

static size_t gmld_section_length(const GmSection*source)
{
	switch(source->stype)
	{
		case(GMLD_SYMTAB):
		{
			size_t ln=0;
			for(size_t i=0; i<source->entries_count; i++)
				ln+=(strlen(source->data.symbols[i].name)+1);
			ln+=(source->entries_count)*sizeof(gm_symtab_entry);
			return ln;
		}
		case(GMLD_RELOCTAB):
		{
			size_t ln=0;
			for(size_t i=0; i<source->entries_count; i++)
				ln+=(strlen(source->data.relocations[i].requested_symbol)+1);
			ln+=(source->entries_count)*sizeof(gm_reltab_entry);
			return ln;
		}
		default:
		{ 
			return source->length;
		}
	}
}

static uint8_t*gmld_make_raw(const GmSection* source, size_t*outsize)
{
	switch(source->stype)
	{
		case(GMLD_SYMTAB):
		{
			(*outsize)=gmld_section_length(source);
			uint8_t*ret=malloc(*outsize);
			if(!ret)
			{
				LOG_ERROR("couldn't malloc return buffer");
				return NULL;
			}
			uint8_t*pptr=ret;
			for(size_t i=0; i<source->entries_count; i++)
			{
				gm_symtab_entry empl=
				{
					.ssem=source->data.symbols[i].ssem;
					.stype=source->data.symbols[i].stype;
					.ssecindex=source->data.symbols[i].target->infile_index;
					.offset=source->data.symbols[i].offset;
					.size=source->data.symbols[i].size;
					.syminfo=source->data.symbols[i].syminfo;
				};
				memcpy(pptr, &empl, sizeof(gm_symtab_entry));
				pptr+=sizeof(gm_symtab_entry);
			}
			for(size_t i=0; i<source->entries_count; i++)
			{
				memcpy(pptr, source->data.symbols[i].name, strlen(source->data.symbols[i].name)+1);
				pptr+=strlen(source->data.symbols[i].name)+1;
			}
			return ret;
		}
		case(GMLD_RELOCTAB):
		{
			(*outsize)=gmld_section_length(source);
			uint8_t*ret=malloc(*outsize);
			if(!ret)
			{
				LOG_ERROR("couldn't malloc return buffer");
				return NULL;
			}
			uint8_t*pptr=ret;
			for(size_t i=0; i<source->entries_count; i++)
			{
				gm_reltab_entry entr=
				{
					.target_secid=source->data.relocations[i].target->infile_index;
					.target_offset=source->data.relocations[i].offset;
					.reqs=source->data.relocations[i].reqs;
				};
				memcpy(pptr, &entr, sizeof(gm_reltab_entry));
				pptr+=sizeof(gm_reltab_entry);
			}
			for(size_t i=0; i<source->entries_count; i++)
			{
				memcpy(pptr, source->data.relocations[i].requested_symbol, strlen(source->data.relocations[i].requested_symbol)+1);
				pptr+=strlen(source->data.relocations[i].requested_symbol)+1;
			}
			return ret;
		}
		default:
		{ //should not genrally be called because it's unnecessary allocation
			(*outsize)=source->length;
			uint8_t*ret=malloc(source->length);
			if(!ret)
			{
				LOG_ERROR("couldn't malloc return buffer");
				return NULL;
			}
			memcpy(ret, source->data.raw, source->length);
			return ret;
		}
	}
}

uint8_t*gmld_collect_file(const GmFile* source, size_t*ressize)
{
	size_t total_size=GM_HEADER_SIZE, strts=0;
	total_size+=sizeof(gm_sectable_header);
	for(size_t i=0; i<source->seccount; i++)
	{
		total_size+=sizeof(gm_sectable_entry);
		total_size+=source->sections[i].length;
		total_size+=strlen(source->sections[i].sname)+1;

		strts+=strlen(source->sections[i].sname)+1;	
	}
	uint8_t*out=malloc(total_size);
	if(!out) {LOG_ERROR("couldn't malloc return buffer"); LOG_INFO("returning NULL"); return NULL;}
	(*ressize)=total_size;
	memcpy(out, source->header, GM_HEADER_SIZE);
	size_t*codelen=(void*)(out+16);
	(*codelen)=total_size-GM_HEADER_SIZE;
	uint8_t*printptr=out+GM_HEADER_SIZE;
	gm_sectable_header sechead=
	{
		.seccounter=source->seccount,
		.sectable_offset=GM_HEADER_SIZE+sizeof(gm_sectable_header),
		.strtable_offset=GM_HEADER_SIZE
								+sizeof(gm_sectable_header)
								+sizeof(gm_sectable_entry)*(source->seccount),
		.strtable_size=strts
	};
	memcpy(printptr, &sechead, sizeof(gm_sectable_header));
	printptr+=sizeof(gm_sectable_header);
	size_t codeoff=sechead.strtable_offset+sechead.strtable_size;
	for(size_t i=0; i<source->seccount; i++)
	{
		gm_sectable_entry thisentry=
		{
			.stype=source->sections[i].stype,
			.sflags=source->sections[i].sflags,
			.length=gmld_section_length(&(source->sections[i]));
			.entries=source->sections[i].entries_count,
			.offset=codeoff
		};
		codeoff+=thisentry.length;

		memcpy(printptr, &thisentry, sizeof(gm_sectable_entry));
		printptr+=sizeof(gm_sectable_entry);
	}
	for(size_t i=0; i<source->seccount; i++)
	{
		memcpy(printptr, source->sections[i].sname, strlen(source->sections[i].sname)+1);
		printptr+=strlen(source->sections[i].sname)+1;
	}
	for(size_t i=0; i<source->seccount; i++)
	{
		switch(thisentry.stype)
		{
			case(GMLD_SYMTAB):
			case(GMLD_RELOCTAB):
				{
					size_t blen;
					uint8_t*raw=gmld_make_raw(&(source->sections[i]), &blen);
					if(!raw)
					{
						free(out); return NULL;
					}
					memcpy(printptr, raw, blen);
					free(raw);
					printptr+=blen;
					break;
				}
			default:
				{
					memcpy(printptr, source->sections[i].data.raw, source->sections[i].length); //temporarily copying raw
					printptr+=source->sections[i].length;
				}
	}
	return out;
}

bool gmld_add_section(GmFile*target, const GmSection*section)
{
	GmSection*replacement=malloc(sizeof(GmSection)*(target->seccount+1));
	if(!replacement) {
		LOG_ERROR("replacement section array malloc failed");
		LOG_INFO("returned false");
		return false;
	}
	memcpy(replacement, target->sections, sizeof(GmSection)*(target->seccount));
	replacement[target->seccount]=(GmSection)(*section);
	replacement[target->seccount].infile_index=target->seccount;
	target->seccount++;
	free(target->sections);
	target->sections=replacement;
	return true;
}
