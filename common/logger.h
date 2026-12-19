#ifndef LOGGER_H_
#define LOGGER_H_

typedef struct {
  const char *file;
  int line;
  int col;
} SrcLocation;

typedef enum
{
	LOGGER_ENABLE_ERRORS=	 1u<<0,
	LOGGER_ENABLE_DEBUG=	 1u<<1,
	LOGGER_ENABLE_INFO=		 1u<<2,
	LOGGER_ENABLE_BUG=		 1u<<3,
	LOGGER_ENABLE_WARNINGS=	 1u<<4,
	LOGGER_GET_INFO=		 1u<<5,
	LOGGER_POSIX=			 1U<<6
} LOGGER_STATE;

extern int LOGGER_REAL_GLOBAL_STATE;
extern char*LOGGER_EXEC_NAME;

static int LOGGER_STATE_MODIFY(int newstate)
{
	if(newstate&LOGGER_GET_INFO) return LOGGER_REAL_GLOBAL_STATE;
	else LOGGER_REAL_GLOBAL_STATE=newstate; //as d
}

#define LOGGER_STATE LOGGER_STATE_MODIFY(LOGGER_GET_INFO)

static void LOGGER_SET_ERRORS(int fl)
{
	if(fl) LOGGER_STATE_MODIFY(LOGGER_STATE|LOGGER_ENABLE_ERRORS);
	else   LOGGER_STATE_MODIFY(LOGGER_STATE&(~LOGGER_ENABLE_ERRORS));
}

static void LOGGER_SET_INFO(int fl)
{
	if(fl) LOGGER_STATE_MODIFY(LOGGER_STATE|LOGGER_ENABLE_INFO);
	else   LOGGER_STATE_MODIFY(LOGGER_STATE&(~LOGGER_ENABLE_INFO));
}

static void LOGGER_SET_WARNINGS(int fl)
{
	if(fl) LOGGER_STATE_MODIFY(LOGGER_STATE|LOGGER_ENABLE_WARNINGS);
	else   LOGGER_STATE_MODIFY(LOGGER_STATE&(~LOGGER_ENABLE_WARNINGS));
}

static void LOGGER_SET_BUG(int fl)
{
	if(fl) LOGGER_STATE_MODIFY(LOGGER_STATE|LOGGER_ENABLE_BUG);
	else   LOGGER_STATE_MODIFY(LOGGER_STATE&(~LOGGER_ENABLE_BUG));
}

static void LOGGER_SET_DEBUG(int fl)
{
	if(fl) LOGGER_STATE_MODIFY(LOGGER_STATE|LOGGER_ENABLE_DEBUG);
	else   LOGGER_STATE_MODIFY(LOGGER_STATE&(~LOGGER_ENABLE_DEBUG));
}

#define PRINT_ERROR(loc, fmt, ...) \
    fprintf(stderr, "%s:%d:%d: [ERROR]: " fmt "\n", (loc).file, (loc).line, (loc).col, ##__VA_ARGS__)
#define PRINT_BUG(loc, fmt, ...) \
    fprintf(stderr, "%s:%d:%d: [BUG]: " fmt "\n", (loc).file, (loc).line, (loc).col, ##__VA_ARGS__)
#define PRINT_DEBUG(loc, fmt, ...) \
    fprintf(stderr, "%s:%d:%d: [DEBUG]: " fmt "\n", (loc).file, (loc).line, (loc).col, ##__VA_ARGS__)
#define PRINT_INFO(loc, fmt, ...) \
    fprintf(stderr, "%s:%d:%d: [INFO]: " fmt "\n", (loc).file, (loc).line, (loc).col, ##__VA_ARGS__)
#define PRINT_WARNING(loc, fmt, ...) \
    fprintf(stderr, "%s:%d:%d: [WARNING]: " fmt "\n", (loc).file, (loc).line, (loc).col, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) \
	do { if(LOGGER_STATE&LOGGER_ENABLE_ERRORS) { if(LOGGER_STATE&LOGGER_POSIX) fprintf(stderr, "%s: "fmt"\n", LOGGER_EXEC_NAME, ##__VA_ARGS__); else fprintf(stderr, "%s:%d: [ERROR]: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__); }}while(false)
#define LOG_BUG(fmt, ...) \
	do { if(LOGGER_STATE&LOGGER_ENABLE_BUG) { if(LOGGER_STATE&LOGGER_POSIX) fprintf(stderr, "%s: "fmt"\n", LOGGER_EXEC_NAME, ##__VA_ARGS__); else fprintf(stderr, "%s:%d: [BUG]: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__); }}while(false)
#define LOG_DEBUG(fmt, ...) \
	do { if(LOGGER_STATE&LOGGER_ENABLE_DEBUG) { if(LOGGER_STATE&LOGGER_POSIX) fprintf(stderr, "%s: "fmt"\n", LOGGER_EXEC_NAME, ##__VA_ARGS__); else fprintf(stderr, "%s:%d: [DEBUG]: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__); }}while(false)
#define LOG_INFO(fmt, ...) \
	do { if(LOGGER_STATE&LOGGER_ENABLE_INFO) { if(LOGGER_STATE&LOGGER_POSIX) fprintf(stderr, "%s: "fmt"\n", LOGGER_EXEC_NAME, ##__VA_ARGS__); else fprintf(stderr, "%s:%d: [INFO]: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__); }}while(false)
#define LOG_WARNING(fmt, ...) \
	do { if(LOGGER_STATE&LOGGER_ENABLE_WARNINGS) { if(LOGGER_STATE&LOGGER_POSIX) fprintf(stderr, "%s: "fmt"\n", LOGGER_EXEC_NAME, ##__VA_ARGS__); else fprintf(stderr, "%s:%d: [WARNING]: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__); }}while(false)


#endif
