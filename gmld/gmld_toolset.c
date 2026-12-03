#include "gmld_defs.h"
#include "gmld_toolset.h"

#include "format.h" 
#include "logger.h"

#include <stdlib.h> 
#include <string.h>

static bool gmld_check_symtab(const uint8_t*file, const gm_sectable_entry*symtab);

bool gmld_check_format(const uint8_t*file, size_t buflen)
{
	if(buflen<GM_HEADER_SIZE+sizeof(gm_sectable_header))
	{
		LOG_INFO("Invalid file size");
		return false;
	}
	for(size_t i=0; i<sizeof(GM_MAGIC); i++)
		if(file[i]!=GM_MAGIC[i])
		{
			LOG_INFO("GM_MAGIC not in the file");
			return false;
		}
	size_t*codelen=(void*)(file+16);
	if(buflen-GM_HEADER_SIZE!=(*codelen))
	{
		LOG_ERROR("code length doesn't match");
		LOG_ERROR("%zu (in gm file header) != %zu (in reality)", *codelen, buflen-GM_HEADER_SIZE);
		return false;
	}
	gm_sectable_header*sechead=(void*)(file+GM_HEADER_SIZE);
	if(sechead->seccounter==0) return true;
	if(buflen<(GM_HEADER_SIZE+sizeof(gm_sectable_header)+sizeof(gm_sectable_entry)*sechead->seccounter))
	{
		LOG_ERROR("file can not fit its section table");
		LOG_ERROR("%zu < %zu", buflen, GM_HEADER_SIZE+sizeof(gm_sectable_header)+sizeof(gm_sectable_entry)*sechead->seccounter);
		return false;
	}
	if(buflen<=sechead->strtable_offset)
	{
		LOG_ERROR("sectable string table is OOB");
		LOG_ERROR("strtable offset by %zu", sechead->strtable_offset);
		return false;
	}
	if(sechead->sectable_offset!=(GM_HEADER_SIZE+sizeof(gm_sectable_header)))
	{
		LOG_ERROR("non-standard sectable location ... unsupported");
		LOG_ERROR("%zu instead of %zu", sechead->sectable_offset, GM_HEADER_SIZE+sizeof(gm_sectable_header));
		return false;
	}
	char*rptr=(void*)(file+sechead->strtable_offset);
	for(size_t i=0; i<sechead->seccounter; i++)
	{
		while(1)
		{
			if((uint8_t*)rptr-file>=buflen)
			{
				LOG_ERROR("went OOB while parsing strtable");
				LOG_ERROR("parsing for #%zu section", i);
				return false;
			}
			if(*rptr=='\0') {rptr++; break;}
			rptr++;
		}
	} //rptr now points at first byte after strtable
	if(sechead->strtable_size!=((uint8_t*)rptr-(file+sechead->strtable_offset))) //0 1 2 3 4 5 6 7
	{
		LOG_ERROR("string table size is invalid");
		LOG_ERROR("%zu (in header) != %zu (in reality)", sechead->strtable_size, (uint8_t*)rptr-(file+sechead->strtable_offset));
	}
	gm_sectable_entry*entr=(void*)(file+sechead->sectable_offset);
	for(size_t i=0; i<sechead->seccounter; i++)
	{
		if(entr->offset<sechead->strtable_offset)
		{
			LOG_ERROR("section data overlaps with section table");
			LOG_ERROR("%zu (section start) < %zu (sectable end)", entr->offset, sechead->strtable_offset);
			return false;
		}
		if(entr->offset<(sechead->strtable_offset+sechead->strtable_size))
		{
			LOG_ERROR("section data overlaps with section string table");
			LOG_ERROR("%zu (section start) < %zu (string table end)", entr->offset, sechead->strtable_offset+sechead->strtable_size);
			return false;
		}
		if(entr->offset>=buflen)
		{
			LOG_ERROR("section offset is OOB");
			return false;
		}
		if((entr->offset+entr->length)>buflen)
		{
			LOG_ERROR("section data goes OOB");
			return false;
		}
		entr++;
	}
	return true;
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
	sechead=*((gm_sectable_header*)(void*)(file+GM_HEADER_SIZE));
	//memcpy(&sechead, (uint8_t*)file+GM_HEADER_SIZE, sizeof(sechead));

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
		//ret[i].sname=secnameptr;
		ret[i].sname=malloc(strlen(secnameptr)+1);
		if(!ret[i].sname)
		{
			LOG_ERROR("failed to allocate secname string");
			LOG_INFO("of length %zu", strlen(secnameptr)+1);
			for(size_t i1=0; i1<i; i1++)
				free(ret[i1].sname);
			free(ret);
			return NULL;
		}
		memcpy(ret[i].sname, secnameptr, strlen(secnameptr)+1);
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

static uint8_t*gmld_make_raw(const GmSection* source, size_t*outsize) //ALWAYS allocates new buffer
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
					.ssem=source->data.symbols[i].ssem,
					.stype=source->data.symbols[i].stype,
					.ssecindex=source->data.symbols[i].target->infile_index, //causes invalid read after GmFile->sections is reallocated
					.offset=source->data.symbols[i].offset,
					.size=source->data.symbols[i].size,
					.syminfo=source->data.symbols[i].syminfo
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
					.target_secid=source->data.relocations[i].target->infile_index,
					.target_offset=source->data.relocations[i].offset,
					.reqs=source->data.relocations[i].reqs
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
		//total_size+=source->sections[i].length;
		total_size+=gmld_section_length(&(source->sections[i]));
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
			.length=gmld_section_length(&(source->sections[i])),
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
		switch(source->sections[i].stype)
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
	for(size_t i=0; i<target->seccount; i++)
	{
		switch(replacement[i].stype)
		{
			case(GMLD_SYMTAB):
			{
				for(size_t i1=0; i1<replacement[i].entries_count; i1++)
					replacement[i].data.symbols[i1].target=
						replacement+(replacement[i].data.symbols[i1].target->infile_index);
				break;
			}
			case(GMLD_RELOCTAB):
			{
				for(size_t i1=0; i1<replacement[i].entries_count; i1++)
					replacement[i].data.relocations[i1].target=
						replacement+(replacement[i].data.relocations[i1].target->infile_index);
				break;
			}
		}
	}
	free(target->sections);
	target->sections=replacement;
	return true;
}

bool gmld_mark_symbol(GmSection*symtab, const GmSection*target, const GmSymbol*symbol)
{
	if(!(symtab->stype==GMLD_SYMTAB)) 
	{
		LOG_ERROR("wrong section type to record a symbol into");
		return false;
	}
	GmSymbol*rl=malloc(sizeof(GmSymbol)*(symtab->entries_count+1));
	if(!rl)
	{
		LOG_ERROR("couldn't relocate symtab section buffer");
		return false;
	}
	memcpy(rl, symtab->data.symbols, sizeof(GmSymbol)*(symtab->entries_count));
	rl[symtab->entries_count]=(GmSymbol)(*symbol);
	rl[symtab->entries_count].target=target;
	free(symtab->data.symbols);
	symtab->data.symbols=rl;
	symtab->entries_count++;
	return true;
}
