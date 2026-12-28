/* the associative memory of form and fed; file form.am: name\0text\0 ... */
struct item { struct item *next; char *nm, *text; };
extern struct item *mem;
void load(void), save(void);
char *find(struct item *, char *);
void add(struct item **, char *, char *);
