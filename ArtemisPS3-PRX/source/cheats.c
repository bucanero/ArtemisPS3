/*
 * The cheat list (cheats.h).  A code list is
 *
 *   Name
 *   1                  constant write: 1 or T
 *   <code lines>
 *   #
 *
 * Each cheat is kept as a code list of its own with the flag line "1", so the
 * engine runs it on a forced pass (attach, switched on) and on periodic
 * passes; the cheat's state decides which passes it gets.
 */
#include <string.h>
#include <sys/file.h>
#include "cheats.h"

void *malloc(size_t size);      /* the XMB's allocator (libvsh) */
void free(void *ptr);

#define FILE_MAX        (1024 * 1024)

static cheat_t *cheats;         /* count entries, allocated by cheats_load */
static int count;

void cheats_free(void)
{
	int i;

	for (i = 0; i < count; i++)
		free(cheats[i].list);
	free(cheats);
	cheats = NULL;
	count = 0;
}

int cheats_count(void) { return count; }
cheat_t *cheats_get(int i) { return i >= 0 && i < count ? &cheats[i] : NULL; }

static char *read_file(const char *path, size_t *len)
{
	sysFSStat st;
	s32 fd;
	u64 got = 0;
	char *buf;

	*len = 0;
	if (sysLv2FsStat(path, &st) != 0 || st.st_size == 0 || st.st_size > FILE_MAX)
		return NULL;
	buf = malloc(st.st_size + 1);
	if (!buf)
		return NULL;
	if (sysLv2FsOpen(path, SYS_O_RDONLY, &fd, 0, NULL, 0) == 0) {
		sysLv2FsRead(fd, buf, st.st_size, &got);
		sysLv2FsClose(fd);
	}
	buf[got] = 0;
	*len = got;
	return buf;
}

/* The next line of [p, end): returns its start and length without the line
   end (\n, \r\n), and moves p past it. */
static const char *next_line(const char **p, const char *end, size_t *len)
{
	const char *s = *p, *e = s;

	while (e < end && *e != '\n')
		e++;
	*p = e < end ? e + 1 : e;
	*len = e - s;
	while (*len && (s[*len - 1] == '\r' || s[*len - 1] == ' ' || s[*len - 1] == '\t'))
		(*len)--;
	return s;
}

static void add_cheat(const char *name, size_t name_len, int constant, const char *body, size_t body_len)
{
	cheat_t *c = &cheats[count];

	if (name_len > 0xFFFF)
		name_len = 0xFFFF;
	/* name \n 1 \n body (code lines, then the "#" line) */
	c->list = malloc(name_len + 3 + body_len + 1);
	if (!c->list)
		return;
	memcpy(c->list, name, name_len);
	memcpy(c->list + name_len, "\n1\n", 3);
	memcpy(c->list + name_len + 3, body, body_len);
	c->len = name_len + 3 + body_len;
	c->list[c->len] = 0;
	c->name_len = name_len;
	c->state = constant ? CHEAT_CONST : CHEAT_ONCE;
	count++;
}

/* Walk the cheats of [text, text+len).  With cheats == NULL it only counts
   them; otherwise it adds them (up to max). */
static int parse(const char *text, size_t len, int max)
{
	const char *p = text, *end = text + len, *line;
	size_t l;
	int n = 0;

	while (p < end && n < max) {
		const char *name, *body;
		size_t name_len;
		int constant;

		name = next_line(&p, end, &name_len);           /* name (skip blank lines) */
		if (!name_len)
			continue;
		line = next_line(&p, end, &l);                  /* flag */
		constant = l > 0 && (line[0] == '1' || line[0] == 'T' || line[0] == 't');
		body = p;
		while (p < end) {                               /* code lines up to "#" */
			line = next_line(&p, end, &l);
			if (l == 1 && line[0] == '#')
				break;
		}
		if (cheats)
			add_cheat(name, name_len, constant, body, p - body);
		n++;
	}
	return n;
}

int cheats_load(const char *path)
{
	size_t len;
	char *text = read_file(path, &len);
	int n;

	cheats_free();
	if (!text)
		return 0;
	n = parse(text, len, CHEATS_MAX);               /* count, then allocate */
	if (n > 0)
		cheats = malloc(n * sizeof(cheat_t));
	if (cheats)
		parse(text, len, n);
	free(text);
	return count;
}
