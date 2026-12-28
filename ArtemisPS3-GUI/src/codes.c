#include <stdio.h>
#include <malloc.h>
#include <string.h>
#include <assert.h>
#include <unistd.h>
#include <math.h>
#include <assert.h>
#include <sysutil/video.h>
#include <time.h>
#include <dirent.h> 
#include <ctype.h>
#include <sys/file.h>
#include <sys/stat.h>

#include "codes.h"
#include "common.h"

/*
 * Function:		parseVTID_ParseTitleID()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Locates the title id text with a name
 * Arguments:
 *  text:			Name of game
 *  length:			Pointer to int. Set to length of title id text on return
 * Return:			Offset to title id text
 */
int parseVTID_ParseTitleID(char * text, int * length)
{
	int len = strlen(text) - 8, off = 0;
	*length = 0;

	for (off = 0; off < len; off++)
	{
		if (is_char_letter(text[off]) == SUCCESS &&
			is_char_letter(text[off + 1]) == SUCCESS &&
			is_char_letter(text[off + 2]) == SUCCESS &&
			is_char_letter(text[off + 3]) == SUCCESS &&
			is_char_integer(text[off + 4]) == SUCCESS &&
			is_char_integer(text[off + 5]) == SUCCESS &&
			is_char_integer(text[off + 6]) == SUCCESS &&
			is_char_integer(text[off + 7]) == SUCCESS &&
			is_char_integer(text[off + 8]) == SUCCESS)
		{
			*length = 10;
			return off;
		}
	}

	return -1;
}

/*
 * Function:		parseVTID_ParseVersion()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Locates the version text with a name
 * Arguments:
 *	text:			Name of game
 *  length:			Pointer to int. Set to length of version text on return
 * Return:			Offset to version text
 */
int parseVTID_ParseVersion(char * text, int * length)
{
	int len = strlen(text), x = 0, off = 0;

	for (off = 0; off < (len - 2); off++)
	{
		if (off == 0 && (text[off] == 'v' || text[off] == 'V') && is_char_integer(text[off + 1]) == SUCCESS)
			break;
		else if (text[off] == ' ' && (text[off + 1] == 'v' || text[off + 1] == 'V') && is_char_integer(text[off + 2]) == SUCCESS)
		{
			off++;
			break;
		}
		else if (text[off + 2] == '.' &&
				is_char_integer(text[off]) == SUCCESS &&
				is_char_integer(text[off + 1]) == SUCCESS &&
				is_char_integer(text[off + 3]) == SUCCESS &&
				is_char_integer(text[off + 4]) == SUCCESS)
			break;
	}

	if (off == len)
	{
		*length = 0;
		return -1;
	}

	while (x < (len - off - 1))
	{
		if (text[off + 1 + x] == ' ')
			break;
		x++;
	}

	*length = x;
	return off;
}

/*
 * Function:		parseVTID()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Attempts to extract the version and title id of a game from the name of the file
 * Arguments:
 *	in:				game_entry (with name)
 * Return:			void
 */
void parseVTID(struct game_entry * in)
{
	int name_len = strlen(in->name);
	int length = 0, x = 0;

	//Version, starts with a v, 4/5 letters follow as ##.## or #.##
	int vOff = parseVTID_ParseVersion(in->name, &length);
	if (vOff >= 0 && (length == 4 || length == 5))
	{
		char * v = (char*)(&in->name[vOff]);
		in->version = (char*)malloc(length + 2);
		memcpy(in->version, v, length+1);
		in->version[length + 1] = '\0';

		for (x = 0; x < (name_len - vOff - length - 2); x++)
		{
			v[x] = v[x + length + 2];
		}
		v[x] = '\0';

		name_len = strlen(in->name);
	}

	//TitleID, starts with [, 9 letters follow as XXXX#####, ends with ]
	int tOff = parseVTID_ParseTitleID(in->name, &length);
	if (tOff >= 0 && length == 10) //found, verify 4 letters, 5 numbers
	{
		char * t = (char*)(&in->name[tOff]);
		in->title_id = (char*)malloc(length);
		memcpy(in->title_id, t, length-1);
		in->title_id[length - 1] = '\0';

		for (x = 0; x < (name_len - tOff - length); x++)
		{
			t[x] = t[x + length];
		}
		t[x] = '\0';
	}
}

/*
 * Function:		stripExt()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Removes the extension from a filename
 * Arguments:		
 *	filename:		String	
 * Return:			Pointer (as char *) to the resulting string
 */
char * stripExt(const char * filename)
{
    int len = strlen(filename);
    
    while (filename[len] != '.' && len > 0)
        len--;
    
    if (len == 0)
    {
        char * r = (char *)malloc(strlen(filename) + 1);
        memcpy(r, filename, strlen(filename));
        r[strlen(filename)] = 0;
        return r;
    }
    else
    {
        char * b = (char *)malloc(len + 1);
        memcpy(b, filename, len);
        b[len] = 0;
        return b;
    }
}

/*
 * Function:		isExist()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Whether a path exists as a file or directory
 * Arguments:
 *	path:			Path to file/dir
 * Return:			1 if true, 0 if false
 */
int isExist(const char* path)
{
    int isf = file_exists(path) == SUCCESS;
    int isd = dir_exists(path) == SUCCESS;
    
    return isf | isd;
}

/*
 * Function:		getFileSize()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Removes the extension from a filename
 * Arguments:
 *	path:			Path to file
 * Return:			Size of file as long (== 0 if failed)
 */
long getFileSize(const char * path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return 0;
    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);
    
    fclose(f);
    
    return fsize;
}

/*
 * Function:		EndsWith()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Checks to see if a ends with b
 * Arguments:
 *	a:				String
 *	b:				Potential end
 * Return:			1 if true, 0 if false
 */
int EndsWith(char * a, char * b)
{
    int al = strlen(a), bl = strlen(b);
    
    if (al < bl)
        return 0;
    if (al == bl)
        return !strcmp(a, b);
    
    int x = al - bl;
    for (; x < al; x++)
        if (a[x] != b[(x + bl) - al])
            return 0;
    
    return 1;
}

/*
 * Function:		getDirListSize()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Calculates the number of .ncl files in a directory
 * Arguments:
 *	path:			path to directory
 * Return:			Number of results
 */
long getDirListSize(const char * path)
{
    DIR *d;
    struct dirent *dir;
    d = opendir(path);
    
    char fullPath[256];
    int count = 0;
    
    if (d)
    {
        
        while ((dir = readdir(d)) != NULL)
        {
            if (strcmp(dir->d_name, ".") != 0 && strcmp(dir->d_name, "..") != 0)
            {
                snprintf(fullPath, sizeof(fullPath)-1, "%s%s", path, dir->d_name);
                if (file_exists(fullPath) == SUCCESS && EndsWith(dir->d_name, ".ncl"))
                {
                    count++;
                }
            }
        }
        
        closedir(d);
    }
    
    return count;
}

/*
 * Function:		removeAtIndex()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		removes a single char from a string at index i
 * Arguments:
 *	str:			String
 *	i:				Index
 * Return:			void
 */
void removeAtIndex(char * str, int i)
{
    memmove(str+i, str+i+1, strlen(str) - i);
}

/*
 * Function:		readFileBuffered()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Reads the specified file into a buffer
 * Arguments:
 *	path:			Path to file
 *	buffer:			Buffer to store file in (file size should be grabbed and allocated before calling readFileBuffered())
 * Return:			void
 */
void readFileBuffered(const char * path, char * buffer)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return;
    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (fsize <= 0)
        return;
    
    char * string = malloc(fsize + 1);
    fread(string, fsize, 1, f);
    fclose(f);

    string[fsize] = 0;
    
    // Without the UTF-8 mark some editors put at the start of the file
    int bom = (fsize >= 3 && memcmp(string, "\xEF\xBB\xBF", 3) == 0) ? 3 : 0;
    fsize -= bom;

    memcpy(buffer, string + bom, fsize);
    buffer[fsize] = 0;          // removeAtIndex() needs the end
    free(string);
    
    //printf("\nBefore:\n%s\n\nAfter:\n", buffer);
    
    //Remove all '\r'
    int c = 0, len = fsize;
    for (c = 0; c < len; c++)
    {
        if (buffer[c] == '\r')
        {
            //printf ("\\r found at %d\n", c);
            removeAtIndex(buffer, c);
            c--; len--;
            //buffer[c] = '\n';
        }
        if (buffer[c] == '\n' && buffer[c+1] == '\n')
        {
            removeAtIndex(buffer, c);
            c--; len--;
        }
    }
    
    //writeFile("/dev_hdd0/tmp/art2.txt", "\r\r\n\n", buffer);
    
    buffer[len] = 0;
    //printf("%s\n\n", buffer);
}

/*
 * Function:		writeFile()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Writes the contents or a and b to the specified file
 * Arguments:
 *	path:			Path to file
 *	a:				File to be written
 *	b:				Written right after a (no newlines or anything)
 * Return:			void
 */
void writeFile(const char * path, char * a, char * b)
{
    FILE *fp;

    fp = fopen(path, "w");
    if(fp == NULL)
        return;
    fprintf(fp, "%s%s", a, b);
    fclose(fp);
}

/*
 * Function:		readFile()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		reads the contents of a file into a new buffer
 * Arguments:
 *	path:			Path to file
 * Return:			Pointer to the newly allocated buffer
 */
char * readFile(const char * path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return NULL;
    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (fsize <= 0)
        return NULL;

    char * string = malloc(fsize + 1);
    fread(string, fsize, 1, f);
    fclose(f);

    string[fsize] = 0;
    return string;
}

/*
 * Function:		findNextLine()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Finds the next instance of '\n' and returns the index
 * Arguments:
 *	buffer:			String
 *	start:			Index to begin searching at
 * Return:			Index of found '\n' or, if none found, the strlen of buffer
 */
int findNextLine(char * buffer, int start)
{
	int len = 0, max = strlen(buffer);
    for (len = start; len < max; len++)
    {
        if (buffer[len] == '\n')
            break;
    }
    return len;
}

/*
 * Function:		findNextTag()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Finds the next instance of "[Z" and returns the index
 * Arguments:
 *	buffer:			String
 *	start:			Index to begin searching at
 * Return:			Index of found "[Z" or, if none found, the strlen of buffer
 */
int findNextTag(char * buffer, int start)
{
    int len = 0;
    for (len = start; len < strlen(buffer); len++)
    {
        if (buffer[len] == '[' && buffer[len+1] == 'Z')
            break;
    }
    return len;
}

/*
 * Function:		findNextEndTag()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Finds the next instance of "[/Z" and returns the index
 * Arguments:
 *	buffer:			String
 *	start:			Index to begin searching at
 * Return:			Index of found "[/Z" or, if none found, the strlen of buffer
 */
int findNextEndTag(char * buffer, int start)
{
    int len = 0;
    for (len = start; len < strlen(buffer); len++)
    {
        if (buffer[len] == '[' && buffer[len+1] == '/' && buffer[len+2] == 'Z')
            break;
    }
    return len;
}

/*
 * Function:		countTags()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Counts the number of tags in a string
 * Arguments:
 *	buffer:			String
 * Return:			Returns the number of tags in a string
 */
int countTags(char * buffer)
{
    int len = strlen(buffer);
    int cnt = 0, x = -1;
    
    while (x < len)
    {
        x = findNextTag(buffer, x+1);
		x = findNextEndTag(buffer, x);
		if (x < len)
			cnt++;
    }
    
    return cnt;
}

/*
 * Function:		findNextBreak()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Finds the next instance of '#' or '}' and returns the index
 * Arguments:
 *	buffer:			String
 *	start:			Index to begin searching at
 * Return:			Index of found '#'/'}' or, if none found, the strlen of buffer
 */
int findNextBreak(char * buffer, int start)
{
	int len = 0, max = strlen(buffer);
    for (len = start; len < max; len++)
    {
        if (buffer[len] == '#' || buffer[len] == '}')
            break;
    }
    return len;
}

/*
 * Function:		ReadOptionFromLine()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Reads all the options (characterized by the [Z..] [/Z..] tags from a given line
 * Arguments:
 *	line:			String
 *	options:		Allocated option_entry struct that will hold the resulting option after the function processes line
 *	ind:			Index of which option to write to within options
 * Return:			Returns the number of options (and the options themselves within the arg options)
 */
int ReadOptionFromLine(char * line, struct option_entry * options, int ind)
{
    options[ind].line = line;
    
    int x = 0, len = strlen(line), c = 0, i = 0;
    
    while (x < len)
    {
        if (line[x] == '=')
            c++;
        x++;
    }
    
    options[ind].value = calloc(c + 1, sizeof(char *));
    options[ind].name = calloc(c + 1, sizeof(char *));
    
    x = 0;
    while (x < len)
    {
        if (x >= len)
            break;
        int oldX = x;
        
        while (x < len && line[x] != '=' && line[x] != ';')
            x++;
        
        if (line[x] == '=')
            options[ind].value[i] = (char*)&line[oldX];
        else if (options[ind].value[i])     // a part without '=' isn't an option
        {
            options[ind].name[i] = (char*)&line[oldX];
            i++;
        }
        
        line[x] = 0;
        
        x++;
    }
    
    return i;
}

/*
 * Function:		ReadOptions()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Reads the options (characterized by [Z..] [/Z..] tags from a given code
 * Arguments:
 *	code:			Code to process
 *	count:			Pointer to int (set to the number of tags within the code)
 * Return:			Returns an array of option_entry and the count at *count
 */
struct option_entry * ReadOptions(struct code_entry code, int * count)
{
    if (code.name == NULL || code.codes == NULL)
        return NULL;
    
    int len = strlen(code.codes);
    int x = 0, y = 0, cnt = 0, c = 0;
    char * buffer = code.codes;
    
    cnt = countTags(buffer);
    
    if (cnt <= 0)
        return NULL;
    
    struct option_entry * ret = (struct option_entry *)malloc(sizeof(struct option_entry) * cnt);
    memset(ret, 0, sizeof(struct option_entry) * cnt);
    
    while (x < len && c < cnt)
    {
        //Find tags
        x = findNextTag(buffer, x) + 1;
        int id = 0;
        while (x < len && buffer[x] == 'Z') { id++; x++; }
        
        if (id <= 0)
            break;
        
        y = findNextEndTag(buffer, x);
        
        int xOff = (buffer[x] == ']') ? x + 1 : x;      // after the tag
        char * line = malloc(y - xOff + 1);
        memcpy(line, &buffer[xOff], y - xOff);
        line[y - xOff] = 0;
        ret[c].size = ReadOptionFromLine(line, ret, c);
        ret[c].id = id;
        
        //free(line);
        
        c++;
    }
    
    if (c == 0)
    {
        free(ret);
        return NULL;
    }
    *count = c;
    return ret;
}

/*
 * Function:		ReadNCL()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Reads an entire NCL file into an array of code_entry
 * Arguments:
 *	path:			Path to ncl
 *	_count_count:	Pointer to int (set to the number of codes within the ncl)
 * Return:			Returns an array of code_entry, null if failed to load
 */
struct code_entry * ReadNCL(const char * path, int * _code_count)
{
    int name_length, code_len = 0, code_count = 0, cur_count = 0, cur_line = 0, load_old_format = 0;
    int fileSize = getFileSize(path);
	if (fileSize <= 0)
		return NULL;
    char * buffer = (char *)malloc(fileSize + 1);
    readFileBuffered(path, buffer);
    //printf ("buffer=%s\n", buffer);
    int x = 0, bufferLen = strlen(buffer);
    for (x = 0; x < bufferLen; x++)
    {
        if (buffer[x] == '#' || buffer[x] == '}')
            code_count++;
    }
        
    if (code_count <= 0)
        return NULL;
    
    
    *_code_count = code_count;
    struct code_entry * ret = (struct code_entry *)malloc(sizeof(struct code_entry) * (code_count));
    memset(ret, 0, sizeof(struct code_entry) * (code_count));
    for (x = 0; x < bufferLen; x++)
    {
        if (cur_count >= code_count)
            break;
        
        if (buffer[x] == '#' || buffer[x] == '}')
        {
            
            if (!ret[cur_count].codes) //purely for the sake of free'ing it later
            {
                ret[cur_count].codes = (char *)malloc(1);
                ret[cur_count].codes[0] = 0;
            }
            
            ret[cur_count].activated = 0;
            ret[cur_count].index = cur_count;
            cur_count++;
            //ret[cur_count].codes = NULL;
            //ret[cur_count].name = NULL;
            cur_line = 0;
            
            if (buffer[x] == '#')
                load_old_format = 0;
            else if (buffer[x] == '}')
                load_old_format = 1;
            
            while (buffer[x] != '\n' && x < bufferLen)
                x++;

        }
        else if (buffer[x] == '{')
        {
            cur_line = -1;
            load_old_format = 1;
        }
        else if (buffer[x] == '\n')
        {
            cur_line++;
        }
        else
        {
            //printf("switch (%d) (%s)\n", cur_line, load_old_format ? "old format" : "new format");
            if (load_old_format)
            {
                switch (cur_line)
                {
                    case 1: //name
                        //Get name length
                        name_length = findNextLine(buffer, x) - x;
                        ret[cur_count].name = (char *)malloc(name_length + 1);
                        memcpy(ret[cur_count].name, &buffer[x], name_length);
                        ret[cur_count].name[name_length] = 0;
                        ret[cur_count].name_offset = x;
                        
                        //printf ("readNCL() :: code[%d].name = %s\n", cur_count, ret[cur_count].name);
                        
                        x += name_length - 1;
                        break;
                    case 0: //constant write
                        ret[cur_count].cwrite = (buffer[x] == '1' || buffer[x] == 'T' || buffer[x] == 't');
                        
                        x = findNextLine(buffer, x) - 1;
                        break;
                    default: //codes
                        if (cur_line < 2)
                            break;
                        
                        code_len = findNextBreak(buffer, x) - x;
                        
                        //printf("cur_count=%d, line=%d, code_len=%d\n", cur_count, cur_line, code_len);
                        

                        ret[cur_count].codes = (char *)malloc(code_len + 1);
                        memcpy(ret[cur_count].codes, &buffer[x], code_len);
                        ret[cur_count].codes[code_len] = 0;
                        ret[cur_count].offset = x;
                        
                        x += code_len - 1;
                        break;
                }
            }
            else
            {
                switch (cur_line)
                {
                    case 0: //name
                        //Get name length
                        name_length = findNextLine(buffer, x) - x;
                        ret[cur_count].name = (char *)malloc(name_length + 1);
                        memcpy(ret[cur_count].name, &buffer[x], name_length);
                        ret[cur_count].name[name_length] = 0;
                        ret[cur_count].name_offset = x;
                        
                        x += name_length - 1;
                        break;
                    case 1: //constant write
                        ret[cur_count].cwrite = (buffer[x] == '1' || buffer[x] == 'T' || buffer[x] == 't');
                        
                        x = findNextLine(buffer, x) - 1;
                        break;
                    default: //codes
                        if (cur_line < 2)
                            break;
                        
                        code_len = findNextBreak(buffer, x) - x;
                        
                        //printf("cur_count=%d, line=%d, x=%d, code_len=%d\n", cur_count, cur_line, x, code_len);

                        ret[cur_count].codes = (char *)malloc(code_len + 1);
                        memcpy(ret[cur_count].codes, &buffer[x], code_len);
                        ret[cur_count].codes[code_len] = 0;
                        ret[cur_count].offset = x;
                        //printf ("readNCL() :: code[%d].name = %s\ncode[%d].codes = %s\n", cur_count, ret[cur_count].name, cur_count, ret[cur_count].codes);
                        
                        x += code_len - 1;
                        break;
                }
            }
            
        }
    }
    
    free (buffer);
    
    //printf ("cur_count=%d,code_count=%d\n", cur_count, code_count);
    
    return ret;
}

/*
 * Editing a cheat's name or a code line.  The change goes to a copy of the
 * cheat file with EDITED_TAG in its name, so the original stays, and Update
 * Local Cheats doesn't undo it.  Later changes go to that copy.  The cheats
 * found with the plugin (FOUND_TAG) aren't in the database: they're changed in
 * their own file.
 */

/* Line number line of codes, without its end.  Returns 1, or 0 if there is no
   such line or it doesn't fit in out. */
int GetCodeLine(const char * codes, int line, char * out, int size)
{
    const char * end;

    while (codes && line-- > 0)
    {
        codes = strchr(codes, '\n');
        if (codes)
            codes++;
    }
    if (!codes || !(end = strchr(codes, '\n')) || end - codes >= size)
        return 0;
    memcpy(out, codes, end - codes);
    out[end - codes] = 0;
    return 1;
}

/* Is it a code the plugin runs: "<type> <address> <value>" in hex, where runs
   of Z stand for an option's value?  Type 1 has text as its value, type 2 a
   decimal number.  Not the lines with option lists, notes, etc. */
int isCodeLineEditable(const char * line)
{
    int field = 0, len[3] = { 0, 0, 0 };
    const char * c;

    for (c = line; *c; c++)
    {
        if (*c < ' ' || *c > '~' || strchr("#{}[]", *c))
            return 0;           // they have a meaning in the file
        if (*c == ' ' && field < 2)
        {
            field++;
            continue;
        }
        len[field]++;
        if (field == 2 && line[0] == '1')
            continue;
        if (!isxdigit((unsigned char)*c) && *c != 'Z' &&
            !(field == 2 && line[0] == '2' && (*c == '.' || *c == '-')))
            return 0;
    }
    return len[0] == 1 && line[0] != 'Z' && len[1] > 0 && len[2] > 0;
}

/* The value's length is how many bytes are written (not for decimal numbers). */
int isValueLengthEqual(const char * a, const char * b)
{
    const char * va = strrchr(a, ' '), * vb = strrchr(b, ' ');

    if (a[0] == '1' && b[0] == '1')
        return strlen(a) == strlen(b);
    return (a[0] == '2' && b[0] == '2') || (va && vb && strlen(va) == strlen(vb));
}

/* A cheat's name is one line of the file, where these end a cheat. */
int isCodeNameValid(const char * name)
{
    return name[strspn(name, " ")] != 0 && !strpbrk(name, "#{}\r\n");
}

/* Is it the user's own file, to change as it is? */
int isOwnList(const char * path)
{
    const char * slash = strrchr(path, '/');

    path = slash ? slash : path;
    return strstr(path, EDITED_TAG) || strstr(path, FOUND_TAG);
}

/* The edited copy's path: "Name (edited) BLES00000 01.00.ncl" in the user
   list's folder. */
void EditedListPath(const char * path, char * out, int size)
{
    const char * dir = (dir_exists(USERLIST_PATH_USB) == SUCCESS) ? USERLIST_PATH_USB : USERLIST_PATH_HDD;
    const char * slash = strrchr(path, '/');
    char * name = stripExt(slash ? slash + 1 : path);
    int length = 0, at = strlen(name), off;

    // before the title ID and the version, if it has them
    off = parseVTID_ParseVersion(name, &length);
    if (off > 0 && (length == 4 || length == 5))
        at = off;
    off = parseVTID_ParseTitleID(name, &length);
    if (off > 0 && off < at)
        at = off;
    while (at > 0 && name[at - 1] == ' ')
        at--;
    snprintf(out, size, "%s%.*s" EDITED_TAG "%s.ncl", dir, at, name, name + at);
    free(name);
}

/* Replaces a part of a cheat (read from the file path) with text: length bytes
   at from in its codes, or its whole name.  Writes the whole file as dest.
   Returns 1, or 0 with nothing changed. */
static int SaveCodeChange(const char * path, const char * dest, struct code_entry * code, int is_name, int from, int length, const char * text)
{
    char tmp[260];
    int count = 0, ok = 0, i, at;
    struct code_entry * list = ReadNCL(path, &count);
    struct code_entry * cur = (list && code->index < count) ? &list[code->index] : NULL;
    char * buffer = (char *)calloc(1, getFileSize(path) + 1);
    FILE * f;

    // the file must still hold what is on the screen
    if (cur && buffer && cur->name && code->name && strcmp(cur->name, code->name) == 0 &&
        cur->codes && code->codes && strcmp(cur->codes, code->codes) == 0)
    {
        at = is_name ? cur->name_offset : cur->offset + from;
        readFileBuffered(path, buffer);
        snprintf(tmp, sizeof(tmp), "%s.tmp", dest);
        if ((f = fopen(tmp, "wb")) != NULL)
        {
            const char * rest = buffer + at + length;

            ok = fwrite(buffer, 1, at, f) == at &&
                 fwrite(text, 1, strlen(text), f) == strlen(text) &&
                 fwrite(rest, 1, strlen(rest), f) == strlen(rest);
            ok = (fclose(f) == 0) && ok;
            if (ok)
            {
                sysLv2FsUnlink(dest);
                ok = sysLv2FsRename(tmp, dest) == 0;
            }
            else
                sysLv2FsUnlink(tmp);
        }
    }
    LOG("SaveCodeChange() :: %s, cheat %d: %s", dest, code->index, ok ? "saved" : "failed");

    free(buffer);
    for (i = 0; list && i < count; i++)
    {
        free(list[i].name);
        free(list[i].codes);
    }
    free(list);
    return ok;
}

/* Changes line number line of a cheat (in the file, and in code). */
int SaveCodeLine(const char * path, const char * dest, struct code_entry * code, int line, const char * text)
{
    const char * p = code->codes, * end;
    char * codes;
    int from;

    while (p && line-- > 0)
        if ((p = strchr(p, '\n')) != NULL)
            p++;
    if (!p || !(end = strchr(p, '\n')))
        return 0;
    from = p - code->codes;
    if (!(codes = (char *)malloc(strlen(code->codes) + strlen(text) + 1)))
        return 0;
    memcpy(codes, code->codes, from);
    strcpy(codes + from, text);
    strcat(codes, end);

    if (!SaveCodeChange(path, dest, code, 0, from, end - p, text))
    {
        free(codes);
        return 0;
    }
    free(code->codes);
    code->codes = codes;
    return 1;
}

/* Changes the name of a cheat (in the file, and in code). */
int SaveCodeName(const char * path, const char * dest, struct code_entry * code, const char * text)
{
    char * name = strdup(text);

    if (!name || !code->name || !SaveCodeChange(path, dest, code, 1, 0, strlen(code->name), text))
    {
        free(name);
        return 0;
    }
    free(code->name);
    code->name = name;
    return 1;
}

/* The file a game's list comes from, and the name, title ID and version in it. */
void SetGamePath(struct game_entry * game, const char * path)
{
    const char * slash = strrchr(path, '/');

    game->path = strdup(path);
    game->name = stripExt(slash ? slash + 1 : path);
    game->version = NULL;
    game->title_id = NULL;
    parseVTID(game);
}

/*
 * Function:		ReadOnlineNCL()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Downloads an entire NCL file into an array of code_entry
 * Arguments:
 *	filename:		File name ncl
 *	_count_count:	Pointer to int (set to the number of codes within the ncl)
 * Return:			Returns an array of code_entry, null if failed to load
 */
struct code_entry * ReadOnlineNCL(const char * filename, int * _code_count)
{ 
	char path[256];
	snprintf(path, sizeof(path)-1, ONLINE_LOCAL_CACHE "%s", filename);

	if (isExist(path))
	{
		struct stat stats;
		stat(path, &stats);
		// re-download if file is +1 day old
		if ((stats.st_mtime + ONLINE_CACHE_TIMEOUT) < time(NULL))
			http_download(ONLINE_URL "codes/", filename, path, 0);
	}
	else
	{
		if (!http_download(ONLINE_URL "codes/", filename, path, 0))
			return NULL;
	}

    return ReadNCL(path, _code_count);
}

/*
 * Function:		UnloadGameList()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Free entire array of game_entry
 * Arguments:
 *	list:			Array of game_entry to free
 *	count:			number of game entries
 * Return:			void
 */
void UnloadGameList(struct game_entry * list, int count)
{
    if (list)
    {
        int x = 0, y = 0, z = 0;
        for (x = 0; x < count; x++)
        {
            if (list[x].name)
            {
                free(list[x].name);
                list[x].name = NULL;
            }

			if (list[x].path)
			{
				free(list[x].path);
				list[x].path = NULL;
			}

			if (list[x].title_id)
			{
				free(list[x].title_id);
				list[x].title_id = NULL;
			}
            
			if (list[x].version)
			{
				free(list[x].version);
				list[x].version = NULL;
			}

            if (list[x].codes)
            {
                for (y = 0; y < list[x].code_count; y++)
                {
                    if (list[x].codes[y].codes)
                    {
                        free (list[x].codes[y].codes);
                        list[x].codes[y].codes = NULL;
                    }
                    if (list[x].codes[y].name)
                    {
                        free (list[x].codes[y].name);
                        list[x].codes[y].name = NULL;
                    }
                    if (list[x].codes[y].options && list[x].codes[y].options_count > 0)
                    {
                        for (z = 0; z < list[x].codes[y].options_count; z++)
                        {
                            if (list[x].codes[y].options[z].line)
                                free(list[x].codes[y].options[z].line);
                            if (list[x].codes[y].options[z].name)
                                free(list[x].codes[y].options[z].name);
                            if (list[x].codes[y].options[z].value)
                                free(list[x].codes[y].options[z].value);
                        }
                        
                        free (list[x].codes[y].options);
                    }
                }
                
                free(list[x].codes);
                list[x].codes = NULL;
            }
        }
        
        free (list);
        list = NULL;
    }
    
    printf ("UnloadGameList() :: Successfully unloaded game list\n");
}

/*
 * Function:		BubbleSortCodeList_Compare()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Compares two code_entry's names for BubbleSort
 * Arguments:
 *	a:				First code
 *	b:				Second code
 * Return:			1 if greater, 0 if less or equal
 */
int QSortCodeList_Compare(const void* a, const void* b)
{
    if (((struct code_entry*) a)->name == NULL || ((struct code_entry*) b)->name == NULL)
        return 0;

    return strcasecmp(((struct code_entry*) a)->name, ((struct code_entry*) b)->name);
}

/*
 * Function:		BubbleSortCodeList()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Sorts the game_entry's codes by name (least to greatest)
 * Arguments:
 *	game:			Game's code list to sort
 * Return:			Returns sorted game list
 */
struct game_entry QSortCodeList(struct game_entry game)
{
    if (game.code_sorted)
        return game;
    
    qsort(game.codes, game.code_count, sizeof(struct code_entry), &QSortCodeList_Compare);
    
    game.code_sorted = 1;
    return game;
}

/*
 * Function:		BubbleSortGameList_Compare()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Compares two game_entry for BubbleSort
 * Arguments:
 *	a:				Code to process
 *	b:				Pointer to int (set to the number of tags within the code)
 * Return:			Returns an array of option_entry and the count at *count
 */
int QSortGameList_Compare(const void* a, const void* b)
{
    if (((struct game_entry*) a)->name == NULL || ((struct game_entry*) b)->name == NULL)
        return 0;

    return strcasecmp(((struct game_entry*) a)->name, ((struct game_entry*) b)->name);
}

/*
 * Function:		BubbleSortGameList()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Sorts array of game_entry by name (least to greatest)
 * Arguments:
 *	games:			Pointer to array of games to be sorted
 *	count:			Number of games in games
 * Return:			void
 */
void QSortGameList(struct game_entry * games, int count)
{
    qsort(games, count, sizeof(struct game_entry), &QSortGameList_Compare);
}

int FilterGameList_Compare(struct game_entry *game, char ** titleids, int count)
{
    for (int i = 0; i < count; i++)
    {
        if (!titleids[i])
            continue;

        if (game->title_id && (strncmp(game->title_id, titleids[i], 9) == 0))
            return 0;

        if (game->name && strstr(game->name, titleids[i]))
            return 0;

    }
    return 1;
}

int FilterInstalledGameList(struct game_entry * games, int count, char ** installed_titleids, int installed_count)
{
    //Allocate so we don't use the stack
    struct game_entry * swap = (struct game_entry *)malloc(sizeof(struct game_entry) * 1);
    int b = 0, t = 0, i;
    
    //Bubble sort
    for (b = (count-1); b > t; b--)
    {
        if (!FilterGameList_Compare(&games[b], installed_titleids, installed_count))
            for (i = t; i < b; i++)
            {
                if (FilterGameList_Compare(&games[i], installed_titleids, installed_count))
                {
                    swap[0]  = games[b];
                    games[b] = games[i];
                    games[i] = swap[0];

                    t = i+1;
                    break;
                }
            }
    }

    free (swap);
    return(b);
}

/*
 * Function:		ReadUserList()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Reads the entire userlist folder into a game_entry array
 * Arguments:
 *	gmc:			Set as the number of games read
 * Return:			Pointer to array of game_entry, null if failed
 */
/*
 * The plugin's index of the local cheat files (CHEATS_INDEX_PATH): a line
 * "<title ID> <full path>" for each title ID in each file's name, so the
 * plugin can list the files for the running game.  Written as the user list
 * is read, then renamed into place.
 */
static void index_add(FILE *f, const char *name, const char *path)
{
    int i, n = strlen(name);

    for (i = 0; f && i + 9 <= n; i++)
    {
        int k, ok = 1;

        for (k = 0; k < 9 && ok; k++)
        {
            char c = name[i + k];
            ok = (k < 4) ? ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) : (c >= '0' && c <= '9');
        }
        // a title ID on its own: not inside a longer run of letters/digits
        if (ok && (i == 0 || !isalnum((unsigned char)name[i - 1])) &&
            (i + 9 == n || !isalnum((unsigned char)name[i + 9])))
        {
            for (k = 0; k < 9; k++)
                fputc(toupper((unsigned char)name[i + k]), f);
            fprintf(f, " %s\n", path);
            i += 8;
        }
    }
}

/* The index for the user list's folder, without reading the list itself
   (only file names): after the cheat database is unpacked (first run,
   Update Local Cheats); ReadUserList() rewrites it when the game list is read. */
void WriteCheatsIndex(void)
{
    const char *userPath = (dir_exists(USERLIST_PATH_USB) == SUCCESS) ? USERLIST_PATH_USB : USERLIST_PATH_HDD;
    FILE *index = fopen(CHEATS_INDEX_PATH ".tmp", "w");
    struct dirent *dir;
    char fullPath[256];
    DIR *d;
    int n = 0;

    if (!index)
        return;
    if ((d = opendir(userPath)) != NULL)
    {
        while ((dir = readdir(d)) != NULL)
        {
            if (!EndsWith(dir->d_name, ".ncl"))
                continue;
            snprintf(fullPath, sizeof(fullPath), "%s%s", userPath, dir->d_name);
            index_add(index, dir->d_name, fullPath);
            n++;
        }
        closedir(d);
    }
    fclose(index);
    sysLv2FsUnlink(CHEATS_INDEX_PATH);
    sysLv2FsRename(CHEATS_INDEX_PATH ".tmp", CHEATS_INDEX_PATH);
    LOG("WriteCheatsIndex() :: %d files in %s", n, userPath);
}

struct game_entry * ReadUserList(int * gmc)
{
    char * userPath;
    if (dir_exists(USERLIST_PATH_USB) == SUCCESS)
        userPath = (char*)USERLIST_PATH_USB;
    else
        userPath = (char*)USERLIST_PATH_HDD;
    
    int game_count = getDirListSize(userPath);
    if (!game_count)
        return NULL;
    struct game_entry * ret = (struct game_entry *)malloc(sizeof(struct game_entry) * game_count);
    *gmc = game_count;
    
    DIR *d;
    struct dirent *dir;
    d = opendir(userPath);
    
    char fullPath[256];
    int cur_count = 0;
    FILE *index = fopen(CHEATS_INDEX_PATH ".tmp", "w");
    
    if (d)
    {
        
        while ((dir = readdir(d)) != NULL)
        {
            if (strcmp(dir->d_name, ".") != 0 && strcmp(dir->d_name, "..") != 0)
            {
                snprintf(fullPath, sizeof(fullPath)-1, "%s%s", userPath, dir->d_name);
                if (file_exists(fullPath) == SUCCESS && EndsWith(dir->d_name, ".ncl"))
                {
                    int ccnt[1] = {0};
                    
                    LOG("ReadUserList() :: Reading %s...", dir->d_name);
                    
                    //ret[cur_count].codes = ReadNCL(fullPath, (int *)ccnt);
					ret[cur_count].codes = NULL;
					ret[cur_count].path = malloc(strlen(fullPath) + 1);
					strcpy(ret[cur_count].path, fullPath);
                    ret[cur_count].code_count = *ccnt;
                    ret[cur_count].name = stripExt(dir->d_name);
                    ret[cur_count].code_sorted = 0;
					ret[cur_count].version = NULL;
					ret[cur_count].title_id = NULL;
					parseVTID(&ret[cur_count]);
					index_add(index, dir->d_name, fullPath);
                    
                    //printf("Successfully read %d codes\n", ret[cur_count].code_count);
                    
                    cur_count++;
                }
            }
        }
        
        closedir(d);
    }

    if (index)
    {
        fclose(index);
        sysLv2FsUnlink(CHEATS_INDEX_PATH);
        sysLv2FsRename(CHEATS_INDEX_PATH ".tmp", CHEATS_INDEX_PATH);
    }

    // only the .ncl files were filled in (game_count counted every entry)
    *gmc = cur_count;
    return ret;
}

/*
 * Function:		ReadOnlineList()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Downloads the entire gamelist file into a game_entry array
 * Arguments:
 *	gmc:			Set as the number of games read
 * Return:			Pointer to array of game_entry, null if failed
 */
struct game_entry * ReadOnlineList(int * gmc)
{
    const char* path = ONLINE_LOCAL_CACHE "games.txt";

	if (isExist(path))
	{
		struct stat stats;
		stat(path, &stats);
		// re-download if file is +1 day old
		if ((stats.st_mtime + ONLINE_CACHE_TIMEOUT) < time(NULL))
			http_download(ONLINE_URL, "games.txt", path, 0);
	}
	else
	{
		if (!http_download(ONLINE_URL, "games.txt", path, 0))
			return NULL;
	}
	
	long fsize = getFileSize(path);
	char *data = readFile(path);
	
	char *ptr = data;
	char *end = data + fsize + 1;

    int game_count = 0;

    while (ptr < end && *ptr)
    {
    	if (*ptr == '\n')
    	{
    		game_count++;
    	}
    	ptr++;
	}
    
    if (!game_count)
        return NULL;
    struct game_entry * ret = (struct game_entry *)malloc(sizeof(struct game_entry) * game_count);
    *gmc = game_count;

    int cur_count = 0;    
    ptr = data;
    
    while (ptr < end && *ptr && cur_count < game_count)
    {
    	char* content = ptr;

        while (ptr < end && *ptr != '\n' && *ptr != '\r')
        {
        	ptr++;
        }
        *ptr++ = 0;

        int ccnt[1] = {0};

//        printf("ReadUserList() :: Reading %s...", content);

		ret[cur_count].codes = NULL;
//			ret[cur_count].path = content;
		ret[cur_count].path = malloc(strlen(content) + 1);
		strcpy(ret[cur_count].path, content);
        ret[cur_count].code_count = *ccnt;
        ret[cur_count].name = stripExt(content);
        ret[cur_count].code_sorted = 0;
		ret[cur_count].version = NULL;
		ret[cur_count].title_id = NULL;
		parseVTID(&ret[cur_count]);

        cur_count++;

        if (ptr < end && *ptr == '\r')
        {
            ptr++;
        }
        if (ptr < end && *ptr == '\n')
        {
            ptr++;
        }
    }

	if (data) free(data);

    return ret;
}

/*
 * Function:		isGameActivated()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Checks if the game has been selected/activated by the user
 * Arguments:
 *	game:			Game to read
 * Return:			1 if selected, 0 if not selected
 */
int isGameActivated(struct game_entry game)
{
    int x = 0;
    for (x = 0; x < game.code_count; x++)
    {
        if (game.codes)
        {
            if (game.codes[x].activated)
                return 1;
        }
    }
    
    return 0;
}

/*
 * Function:		isCodeLineValid()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Checks if the line is a valid code line
 * Arguments:
 *	line:			Line to check
 * Return:			1 if valid, 0 if not valid
 */
int isCodeLineValid(char * line)
{
    int textSpaceCnt = 0;
    int lineLen = strlen(line);
    int spaceCnt = 0;
    int x = 0, z = 0;
    for (x = 0; x < lineLen; x++)
        if (line[x] == ' ')
            spaceCnt++;
    
    int isText = 0, isFloat = 0;
    if (line[0] == '1' && line[1] == ' ')
        isText = 1;
    else if (line[0] == '2' && line[1] == ' ')
        isFloat = 1;
    
    if (!isText && !isFloat)
    {
        //Check number of spaces
        if (spaceCnt != 2)
            return 0;
        
        //Check hex
        for (z = 0; z < lineLen; z++)
        {
            char c = line[z];
            if (c >= 0x61)
                c -= 0x20;
            if (c == ' ')
                textSpaceCnt++;
            
            
            if (!(c == 'A' || c == 'B' || c == 'C' || c == 'D' || c == 'E' || c == 'F' || c == ' ' || c == '\r' || c == '\n' || c == '0' || c == '1' || c == '2' || c == '3' || c == '4' || c == '5' || c == '6' || c == '7' || c == '8' || c == '9'))
            {
                if (textSpaceCnt > 2)
                    return 2;
                
                return 0;
            }
        }
    }
    else if (isText && !isFloat)
    {
        //Check number of spaces
        if (spaceCnt < 2)
            return 0;
        
        //Check hex
        for (z = 0; z < lineLen; z++)
        {
            char c = line[z];
            if (c == ' ')
                textSpaceCnt++;
            if (c >= 0x61)
                c -= 0x20;
            
            if (textSpaceCnt >= 2)
                break;
            
            if (!(c == 'A' || c == 'B' || c == 'C' || c == 'D' || c == 'E' || c == 'F' || c == ' ' || c == '\r' || c == '\n' || c == '0' || c == '1' || c == '2' || c == '3' || c == '4' || c == '5' || c == '6' || c == '7' || c == '8' || c == '9'))
            {
                return 0;
            }
        }
    }
    else if (!isText && isFloat)
    {
        //Check number of spaces
        if (spaceCnt != 2)
            return 0;
        
        //Check hex
        for (z = 0; z < lineLen; z++)
        {
            char c = line[z];
            if (c >= 0x61)
                c -= 0x20;
            if (c == ' ')
                textSpaceCnt++;
            
            if (!(c == '.' || c == '-' || c == 'A' || c == 'B' || c == 'C' || c == 'D' || c == 'E' || c == 'F' || c == ' ' || c == '\r' || c == '\n' || c == '0' || c == '1' || c == '2' || c == '3' || c == '4' || c == '5' || c == '6' || c == '7' || c == '8' || c == '9'))
            {
                if (textSpaceCnt > 2)
                    return 2;
                
                return 0;
            }
        }
    }
    else
        return 0;
    
    return 1;
}

/*
 * Function:        replace_str_id()
 * File:            codes.c
 * Project:         ArtemisPS3-GUI
 * Description:     Replaces all instances of orig with rep in str and returns the pointer of the result
 * Arguments:
 *	str:			String
 *	orig:			To be replaced in str
 *	rep:			Replaces orig in str
 * Return:          Pointer (as char *) to the resulting string
 */
char *replace_str_id(char *str, char *orig, char *rep)
{
    if (!str || !orig || !rep)
        return str;

    LOG("replace_str_id()");

    /* A tag is a run of exactly strlen(orig) 'Z's: longer or shorter runs
     * belong to other options and are left alone.  Count them, then build
     * the result in a new buffer (the old code copied the string onto
     * itself, which broke when rep was longer than orig). */
    size_t id = strlen(orig), nrep = strlen(rep), len = strlen(str), i, run, out = 0;
    int count = 0;

    for (i = 0; i < len; i += run ? run : 1)
    {
        for (run = 0; str[i + run] == 'Z'; run++)
            ;
        if (run == id)
            count++;
    }
    if (count <= 0)
        return str;

    char *buffer = malloc(len - count * id + count * nrep + 1);
    if (!buffer)
        return str;

    for (i = 0; i < len; )
    {
        for (run = 0; str[i + run] == 'Z'; run++)
            ;
        if (run == id)
        {
            memcpy(buffer + out, rep, nrep);
            out += nrep;
            i += run;
        }
        else if (run)
        {
            memcpy(buffer + out, str + i, run);
            out += run;
            i += run;
        }
        else
            buffer[out++] = str[i++];
    }
    buffer[out] = 0;

    free(str);
    return buffer;
}

/*
 * Function:		ParseOptionsID()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Replaces all tags with the count of id
 * Arguments:
 *	buffer:			String
 *	id:				Number of Z's in the tag
 *	replace:		What to replace the tag with
 * Return:			Returns pointer to newly allocated buffer containing the resulting string
 */
char * ParseOptionsID(char * buffer, int id, char * replace)
{
    char orig[id + 1];
    memset(orig, 0, id + 1);
    int o = 0;
    for (o = 0; o < id; o++)
        orig[o] = 'Z';
    
    buffer = replace_str_id(buffer, (char *)orig, replace);
   
    return buffer;
}

/*
 * Function:		ParseOptionsCode()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Parses the options from a given code into buffer
 * Arguments:
 *	code:			Code to process
 *	buffer:			Strings to replace tags with values
 * Return:			Returns pointer to converted buffer string (tags => values)
 */
char * ParseOptionsCode(struct code_entry code, char * buffer)
{
    if (!code.options || code.options_count <= 0)
        return buffer;

    int c = 0;
    for (c = 0; c < code.options_count; c++)
    {
        //printf ("code=%s, buffer=%s, sel=%d\n", code.name, buffer, code.options[c].sel);
        buffer = ParseOptionsID(buffer, code.options[c].id, code.options[c].value[code.options[c].sel]);
    }
    
    //printf ("---buffer = %s\n", buffer);
    return buffer;
}

/*
 * Function:		StripMultilineComments()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Removes multiline comments and its contents from a string
 * Arguments:
 *	buffer:			String
 * Return:			void
 */
void StripMultilineComments(char * buffer)
{
    if (!buffer)
        return;
    
    //find /* in buffer
    int len = strlen(buffer);
    char * p = strstr(buffer, "/*");
    
    while (p)
    {
        int start = p - buffer;
        int end = len;
        
        p = strstr(p + 2, "*/");
        if (p)
        {
            end = (p - buffer) + 2;
        }
            
        if (end < len)
            memmove(&buffer[start], &buffer[end], len - end);
        
        buffer[start + (len - end)] = 0;
        len = start + (len - end);
        
        p = strstr(buffer, "/*");
    }
    
    
}

/*
 * Function:		ShrinkCode()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Removes comments, invalid code lines, and extra lines ("\n\n")
 * Arguments:
 *	buffer:			String
 * Return:			void
 */
void ShrinkCode(char * buffer)
{
    //Strip multiline comments
    StripMultilineComments(buffer);
    
    int x = 0, lineStart = 0, max = strlen(buffer);
    char * line = malloc(max + 1);      // a line can be as long as the whole code
    if (!line)
        return;
    while (x < max)
    {
        if (buffer[x] == '\n')
        {
            // Spaces at the end of the line, such as before a comment (the text of a type 1 line can have them)
            if (strncmp(&buffer[lineStart], "1 ", 2) != 0)
            {
                int end = x;
                while (end > lineStart && (buffer[end-1] == ' ' || buffer[end-1] == '\t'))
                    end--;
                memmove(&buffer[end], &buffer[x], max - x);
                max -= (x - end);
                x = end;
            }
            
            if ((x - lineStart) > 2)
            {
                memcpy(line, &buffer[lineStart], x - lineStart);
                line[x - lineStart] = 0;
                int isValid = isCodeLineValid(line);
                
                if (isValid == 0) //Remove line entirely
                {
                    //strncpy(buffer, buffer, p-buffer); // Copy characters from 'str' start to 'orig' st$
                    //buffer[p-buffer] = '\0';
                    
                    //sprintf(buffer+(p-buffer), "%s%s", rep, p+strlen(orig));
                    
                    memmove(&buffer[lineStart], &buffer[x+1], max - x - 1);
                    max -= (x - lineStart) + 1;
                    x = lineStart - 1;
                }
                else if (isValid == 2) //Remove end part of code (c aaaaaaaa vvvvvvvv anything past here is extra crap we don't need)
                {
                    int start = lineStart, spaceCnt = 0;
                    while (start < max && spaceCnt < 3 && start < x)
                    {
                        if (buffer[start] == ' ')
                            spaceCnt++;
                        start++;
                    }
                    
                    if (spaceCnt > 2)
                    {
                        memmove(&buffer[start], &buffer[x], max - x);
                        max -= (x - start);
                    }
                }
            }
            
            lineStart = x + 1;
        }
        
        x++;
    }
    buffer[max] = 0;
    
    free(line);
}

/*
 * Function:		AppendCode()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Appends a condensed version of the code as a NCL formatted code
 * Arguments:
 *	buffer:			String (allocated), or NULL to start one
 *	len:			Its length, updated
 *	code:			Code to convert to NCL code format
 * Return:			The buffer, moved to a larger one (as it was, if there's no memory)
 */
char * AppendCode(char * buffer, size_t * len, struct code_entry code)
{
    char * codes, * ret;
    size_t size;

    if (!code.name || !code.codes || !(codes = strdup(code.codes)))
        return buffer;
    codes = ParseOptionsCode(code, codes);
    if (!codes)
        return buffer;
    ShrinkCode(codes);

    // name, constant write, codes and end of code
    size = strlen(code.name) + strlen(codes) + sizeof("\n1\n\n#\n");
    ret = (char *)realloc(buffer, *len + size);
    if (ret)
    {
        buffer = ret;
        *len += snprintf(buffer + *len, size, "%s\n%d\n%s%s#\n", code.name, code.cwrite ? 1 : 0, codes,
                         (*codes && codes[strlen(codes) - 1] != '\n') ? "\n" : "");
    }
    free(codes);
    return buffer;
}

/*
 * Function:		ParseActivatedGameList()
 * File:			codes.c
 * Project:			ArtemisPS3-GUI
 * Description:		Parses the selected codes into a ncl file for Artemis PRX to read
 * Arguments:
 *	list:			Array of game_entry to process
 *	count:			Number of games in list
 * Return:			Returns a buffer containing the processed codes in NCL format
 */
char * ParseActivatedGameList(struct game_entry * list, int count)
{
    char * ret = (char *)calloc(1, 1);
    size_t len = 0;
    
    if (list)
    {
        int x = 0, y = 0;
        for (x = 0; x < count; x++)
        {
			if (list[x].codes)
			{
				for (y = 0; y < list[x].code_count; y++)
				{
					if (list[x].codes[y].activated)
					{
						ret = AppendCode(ret, &len, list[x].codes[y]);
					}
				}
			}
        }
    }
    
    return ret;
}

