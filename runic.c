#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// I said it in the README too, but I'll say it once more: I put comments either
// on the same line as the code or before the piece of code, like
// 1 comment
// 2 code
// you'll probably notice that when I talk about the code itself, I describe it in
// the 3rd person, like executes that thing, reads that etc
// I wrote it like that because the code is the one doing it.
// I talk in the 1st person when it's more subjective, like when I say I did it this way
// because of the coding style.
// I wanted to say this from the start so it's clear when I talk about the code itself
// and when it's about me and my coding style problems, etc

#define pi 3.14159265358979323846

// for the colors red green and blue
typedef struct {
	unsigned char r;
	unsigned char g;
	unsigned char b;
} pixel;

// for a ppm image
typedef struct {
	int width; // it's the width
	int height; // it's the height
	int max_val; // maximum value
	pixel *pixels;
} ppmimage;

// for the lsystem rules
typedef struct {
	char symbol; // the symbol itself
	char *successor; // what comes after
} rule;

// for the lsystem command
typedef struct {
	char *axiom; // its axiom
	int nrules; // the number of rules
	rule *rules;
} lsystem;

// for a single character / glyph
typedef struct {
	// these are the actual fields from the format
	int char_code;
	int bbw, bbh;
	int bbxoff, bbyoff;
	int dwx, dwy;
	unsigned char *bitmap;
} glyph;

// a general struct for the bdf format
typedef struct {
	char *char_name;
	int nr_chars; // nr of characters of the name
	glyph * chars[256];
} font;

// this is the boss struct
typedef struct {
	ppmimage *img;
	lsystem *lsys;
	font *current_font;
	char *output; // this is the message printed on redo
} state;

// it's a stack
typedef struct point {
	// so we know where we are in the stack
	state *saved_state;
	struct point *next_point;
} point;

// this is for saving the current state and the stacks
typedef struct {
	state *current_state;
	point *undo_stack;
	point *redo_stack;
} test;

// the turtle's state
typedef struct {
	double x, y;
	double angle;
} turtle_state;

// a stack for the turtle
typedef struct turtle_point {
	// same here, we see where we are in the turtle stack
	turtle_state value;
	struct turtle_point *next;
} turtle_stack;

// converts degrees to radians
double radian(double angle)
{
	// I defined pi myself to be safe,
	// plus it looks better this way tbh
	return angle * pi / 180.0;
}

// turns an int into a string
void int_to_string(int n, char *result)
{
	int i, j, length;
	char aux;
	int copy;
	// if n is 0
	if (!n) {
		result[0] = '0';
		result[1] = '\0';
		return;
	}
	i = 0;
	copy = n;
	// here it takes digit by digit and converts it
	while (copy) {
		result[i] = (copy % 10) + '0';
		copy = copy / 10;
		i++;
	}
	// sets the last character to null
	result[i] = '\0';
	length = i;
	// the digits were read backwards, so it reverses the string
	for (j = 0; j < length / 2; j++) {
		aux = result[j];
		result[j] = result[length - 1 - j];
		result[length - 1 - j] = aux;
	}
}

// converts a hexadecimal char into an int
int hexchar_to_int(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return 0;
}

// converts from hexadecimal to bytes, so to binary
void hex_to_byte(char *hex, unsigned char *result, int bytes)
{
	int i;
	int fd; // first digit
	int sd; // second digit
	for (i = 0; i < bytes; i++) {
		fd = hexchar_to_int(hex[i * 2]);
		sd = hexchar_to_int(hex[i * 2 + 1]);
		// converts from base 16 to base 2
		result[i] = (unsigned char)(fd * 16 + sd);
	}
}

// checks if a pixel is inside the image
int check_inside(int x, int y, int width, int height)
{
	if (x >= 0 && x < width && y >= 0 && y < height)
		return 1;
	else
		return 0;
}

// draws a pixel of an image
void draw_pixel(ppmimage *img, int x, int y, int r, int g, int b)
{
	int column; // the column in the image
	long pos; // meaning position
	// flips it from bottom-up to top-down
	column = img->height - 1 - y;
	if (check_inside(x, column, img->width, img->height)) {
		pos = (long)column * img->width + x; // skips the previous rows
		img->pixels[pos].r = (unsigned char)r;
		img->pixels[pos].g = (unsigned char)g;
		img->pixels[pos].b = (unsigned char)b;
	}
}

// draws a line
void draw_ln(ppmimage *img, int x0, int y0, int x1, int y1, int r, int g, int b)
{
	// this is Bresenham's line algorithm
	int dx, sx, dy, sy, err, e2;
	dx = abs(x1 - x0);
	if (x0 < x1)
		sx = 1;
	else
		sx = -1;
	dy = -abs(y1 - y0);
	if (y0 < y1)
		sy = 1;
	else
		sy = -1;
	err = dx + dy;
	while (1) {
		draw_pixel(img, x0, y0, r, g, b);
		if (x0 == x1 && y0 == y1)
			break;
		e2 = 2 * err;
		if (e2 >= dy) {
			err = err + dy;
			x0 = x0 + sx;
		}
		if (e2 <= dx) {
			err = err + dx;
			y0 = y0 + sy;
		}
	}
}

// pushes a point onto the stack
void push_to_stack(point **stack_top, state *state_to_save)
{
	point *new_point;
	new_point = (point *)calloc(1, sizeof(point));
	// saves the state in the new point
	new_point->saved_state = state_to_save;
	// links the new point to the stack
	new_point->next_point = *stack_top;
	// updates the stack
	*stack_top = new_point;
}

// pops a point from the stack
// returns the state and frees the memory
state *pop_from_stack(point **stack_top)
{
	point *deleted_point;
	state *recovered_state;
	if (!*stack_top)
		return NULL;
	deleted_point = *stack_top; // the point it pops
	// saves the state before deleting the point
	recovered_state = deleted_point->saved_state;
	// makes the next point the top of the stack
	*stack_top = deleted_point->next_point;
	free(deleted_point);
	return recovered_state;
}

// pushes a point onto the turtle stack
void push_turtle_stack(turtle_stack **top, turtle_state value1)
{
	turtle_stack *new_point;
	new_point = (turtle_stack *)calloc(1, sizeof(turtle_stack));
	if (!new_point)
		return;
	// copies x, y and the angle
	new_point->value = value1;
	// and it becomes the new top
	new_point->next = *top;
	*top = new_point;
}

// pops a point from the turtle stack
turtle_state pop_turtle_stack(turtle_stack **top)
{
	turtle_stack *copy;
	turtle_state value1 = {0, 0, 0};
	if (*top) {
		// it's the same process as pushing
		// just reversed
		copy = *top;
		value1 = copy->value;
		*top = copy->next;
		free(copy);
	}
	return value1;
}

// for allocating memory
void allocate_memory(test **function)
{
	// here it just allocates memory
	*function = (test *)calloc(1, sizeof(test));
	(*function)->current_state = (state *)calloc(1, sizeof(state));
}

// frees the memory of an lsystem
void free_lsystem(lsystem *lsys)
{
	// here it just frees the memory used by the lsystem part
	int i;
	if (!lsys)
		return;
	if (lsys->axiom)
		free(lsys->axiom);
	if (lsys->rules) {
		for (i = 0; i < lsys->nrules; i++) {
			if (lsys->rules[i].successor)
				free(lsys->rules[i].successor);
		}
		free(lsys->rules);
	}
	free(lsys);
}

// frees the memory of a font
void free_font(font *f)
{
	// same thing for the font part
	int i;
	if (!f)
		return;
	if (f->char_name)
		free(f->char_name);
	for (i = 0; i < 256; i++) {
		if (f->chars[i]) {
			if (f->chars[i]->bitmap)
				free(f->chars[i]->bitmap);
			free(f->chars[i]);
		}
	}
	free(f);
}

// this empties the whole stack
void empty_stack(point **stack_top)
{
	// here it frees the whole stack
	// I don't think it needs explaining line by line
	point *aux;
	point *current;
	current = *stack_top;
	while (current) {
		aux = current;
		current = current->next_point;
		if (aux->saved_state) {
			if (aux->saved_state->img) {
				free(aux->saved_state->img->pixels);
				free(aux->saved_state->img);
			}
			free_lsystem(aux->saved_state->lsys);
			free_font(aux->saved_state->current_font);
			if (aux->saved_state->output)
				free(aux->saved_state->output);
			free(aux->saved_state);
		}
		free(aux);
	}
	*stack_top = NULL;
}

// for freeing the memory
// for the EXIT command
void free_memory(test *function)
{
	// and here it frees all the memory
	if (!function)
		return;
	if (function->current_state) {
		free_lsystem(function->current_state->lsys);
		free_font(function->current_state->current_font);
		if (function->current_state->img) {
			free(function->current_state->img->pixels);
			free(function->current_state->img);
		}
		if (function->current_state->output)
			free(function->current_state->output);
		free(function->current_state);
	}
	// empties both stacks
	empty_stack(&function->undo_stack);
	empty_stack(&function->redo_stack);
	free(function);
}

// copies the image
// also allocates memory for the pixels
ppmimage *copy_image(ppmimage *src) //source
{
	long area; // the area of the image
	ppmimage *dest; // where the data is copied
	if (!src)
		return NULL;
	dest = (ppmimage *)calloc(1, sizeof(ppmimage));
	// copies the basic things
	dest->width = src->width;
	dest->height = src->height;
	dest->max_val = src->max_val;
	area = (long)src->width * src->height;
	dest->pixels = (pixel *)calloc(area, sizeof(pixel));
	// copies the pixels
	if (src->pixels)
		memcpy(dest->pixels, src->pixels, area * sizeof(pixel));
	return dest;
}

//copies the lsystem of life
lsystem *copy_lsystem(lsystem *src) // source
{
	int i;
	int length;
	int lg; // length
	lsystem *dest; // where the data is copied
	if (!src)
		return NULL;
	dest = (lsystem *)calloc(1, sizeof(lsystem));
	dest->nrules = src->nrules; // copies the nr of rules
	// copies the axiom and allocates space
	if (src->axiom) {
		length = strlen(src->axiom) + 1;
		dest->axiom = (char *)calloc(length, sizeof(char));
		strcpy(dest->axiom, src->axiom);
	}
	// copies the rules
	if (src->rules) {
		dest->rules = (rule *)calloc(src->nrules, sizeof(rule));
		for (i = 0; i < src->nrules; i++) {
			// here it copies the symbols and successors
			dest->rules[i].symbol = src->rules[i].symbol;
			if (src->rules[i].successor) {
				lg = strlen(src->rules[i].successor) + 1;
				dest->rules[i].successor = (char *)calloc(lg, sizeof(char));
				strcpy(dest->rules[i].successor, src->rules[i].successor);
			}
		}
	}
	return dest;
}

// for copying the font
font *copy_font(font *current_font)
{
	int i;
	int byte_row; // octets per row
	int byte_total; // total octets
	int length;
	font *destination; // the font the data is copied to
	glyph *current; // the current glyph it works with
	glyph *dest; // the glyph the data is copied to
	if (!current_font)
		return NULL;
	destination = (font *)calloc(1, sizeof(font));
	if (!destination) {
		free(destination);
		return NULL;
	}
	// copies the nr of characters
	destination->nr_chars = current_font->nr_chars;
	// also copies the name
	if (current_font->char_name) {
		length = strlen(current_font->char_name) + 1;
		destination->char_name = (char *)calloc(length, sizeof(char));
		if (!destination->char_name) {
			free(destination->char_name);
			return NULL;
		}
		strcpy(destination->char_name, current_font->char_name);
	}
	// copies every character
	for (i = 0; i < 256; i++) {
		if (current_font->chars[i]) {
			destination->chars[i] = (glyph *)calloc(1, sizeof(glyph));
			if (!destination->chars[i]) {
				free(destination->chars[i]);
				return NULL;
			}
			// copies the sizes and the positions
			*destination->chars[i] = *current_font->chars[i];
			// copies the bitmap
			if (current_font->chars[i]->bitmap) {
				// to keep the lines shorter
				current = current_font->chars[i];
				dest = destination->chars[i];
				// computes the sizes
				byte_row = (current->bbw + 7) / 8; // calc the octets per row
				byte_total = current->bbh * byte_row; // total octets
				dest->bitmap = (unsigned char *)calloc(byte_total, 1);
				if (!dest->bitmap) {
					free(dest->bitmap);
					return NULL;
				}
				memcpy(dest->bitmap, current->bitmap, byte_total);
			}
		}
	}
	return destination;
}

//copies the state
state *copy_state(state *src)
{
	int length;
	state *destination;
	if (!src)
		return NULL;
	destination = (state *)calloc(1, sizeof(state));
	// saves the states
	destination->img = copy_image(src->img);
	destination->lsys = copy_lsystem(src->lsys);
	destination->current_font = copy_font(src->current_font);
	// also copies the output message if there is one
	if (src->output) {
		length = strlen(src->output) + 1;
		destination->output = (char *)calloc(length, sizeof(char));
		strcpy(destination->output, src->output);
	}
	return destination;
}

// saves the state for undo, but empties the redo stack
void save_undo(test *function)
{
	state *copy;
	// makes a copy of the current state
	copy = copy_state(function->current_state);
	// pushes the copy on top of the undo stack
	push_to_stack(&function->undo_stack, copy);
	// empties the redo stack because what was in it isn't valid anymore
	empty_stack(&function->redo_stack);
}

// applies an undo, so it reverts what was done before
// moves to redo, takes from undo
// for the UNDO command
void execute_undo(test *function)
{
	if (!function->undo_stack) {
		printf("Nothing to undo\n");
		return;
	}
	// puts the current state in redo
	// does this in case the next command is redo, so it knows what to go back to
	push_to_stack(&function->redo_stack, function->current_state);
	// pops the current state from the undo stack
	function->current_state = pop_from_stack(&function->undo_stack);
}

// applies a redo, so it redoes what was there before the undo
// moves to undo, takes from redo
// for the REDO command
void execute_redo(test *function)
{
	if (!function->redo_stack) {
		printf("Nothing to redo\n");
		return;
	}
	// puts the state back in undo
	// does this in case the next command is undo, so it knows what to go back to
	push_to_stack(&function->undo_stack, function->current_state);
	// pops the current state from the redo stack
	function->current_state = pop_from_stack(&function->redo_stack);
	if (function->current_state->output)
		printf("%s\n", function->current_state->output);
}

// saves an image of type ppmimage
// for the SAVE command
void execute_save(char *file_name, ppmimage *img)
{
	long area;
	FILE *f = fopen(file_name, "wb");
	if (!f)
		return;
	// writes the header first
	fprintf(f, "P6\n%d %d\n%d\n", img->width, img->height, img->max_val);
	area = (long)img->width * img->height;
	// writes into the file
	fwrite(img->pixels, sizeof(pixel), area, f);
	fclose(f);
	printf("Saved %s\n", file_name);
}

// reads a ppm image
void execute_load(char *file_name, test *function)
{
	long area;
	char aux[3];
	char width_str[20];
	char height_str[20];
	ppmimage *img;
	FILE *f = fopen(file_name, "rb");
	if (!f) {
		printf("Failed to load %s\n", file_name);
		return;
	}
	// first it saves before deleting
	save_undo(function);
	if (function->current_state->img) {
		free(function->current_state->img->pixels);
		free(function->current_state->img);
		function->current_state->img = NULL;
	}
	// reads the pixels
	img = (ppmimage *)calloc(1, sizeof(ppmimage));
	fscanf(f, "%s", aux);
	// checks the format
	if (strcmp(aux, "P6") != 0) {
		free(img);
		fclose(f);
		return;
	}
	// reads the sizes and the maximum value
	fscanf(f, "%d %d", &img->width, &img->height);
	fscanf(f, "%d", &img->max_val);
	fgetc(f); // to get rid of the newline
	area = (long)img->width * img->height;
	// reads the pixels
	img->pixels = (pixel *)calloc(area, sizeof(pixel));
	fread(img->pixels, sizeof(pixel), area, f);
	fclose(f);
	function->current_state->img = img;
	// for the output on redo
	if (function->current_state->output)
		free(function->current_state->output);
	function->current_state->output = (char *)calloc(300, sizeof(char));
	int_to_string(img->width, width_str);
	int_to_string(img->height, height_str);
	strcpy(function->current_state->output, "Loaded ");
	strcat(function->current_state->output, file_name);
	strcat(function->current_state->output, " (PPM image ");
	strcat(function->current_state->output, width_str);
	strcat(function->current_state->output, "x");
	strcat(function->current_state->output, height_str);
	strcat(function->current_state->output, ")");
	printf("%s\n", function->current_state->output);
}

// reads the lsys files and applies those rules
void execute_lsystem(char *file_name, test *function)
{
	int i;
	int length;
	char aux[256];
	char nr_rules[20];
	FILE *f = fopen(file_name, "r");
	if (!f) {
		printf("Failed to load %s\n", file_name);
		return;
	}
	// first it saves before deleting
	save_undo(function);
	if (function->current_state->lsys) {
		free_lsystem(function->current_state->lsys);
		function->current_state->lsys = NULL;
	}
	// reads the axiom and the rules
	lsystem *new_lsys = (lsystem *)calloc(1, sizeof(lsystem));
	fscanf(f, "%s", aux);
	new_lsys->axiom = (char *)calloc(strlen(aux) + 1, sizeof(char));
	strcpy(new_lsys->axiom, aux);
	fscanf(f, "%d", &new_lsys->nrules);
	new_lsys->rules = (rule *)calloc(new_lsys->nrules, sizeof(rule));
	for (i = 0; i < new_lsys->nrules; i++) {
		// also reads the symbols
		fscanf(f, " %c", &new_lsys->rules[i].symbol);
		fscanf(f, "%s", aux);
		// reads into aux to find out the memory needed
		length = strlen(aux) + 1;
		new_lsys->rules[i].successor = (char *)calloc(length, sizeof(char));
		strcpy(new_lsys->rules[i].successor, aux);
	}
	fclose(f);
	function->current_state->lsys = new_lsys;
	// for the redo message
	if (function->current_state->output)
		free(function->current_state->output);
	function->current_state->output = (char *)calloc(300, sizeof(char));
	int_to_string(new_lsys->nrules, nr_rules);
	strcpy(function->current_state->output, "Loaded ");
	strcat(function->current_state->output, file_name);
	strcat(function->current_state->output, " (L-system with ");
	strcat(function->current_state->output, nr_rules);
	strcat(function->current_state->output, " rules)");
	printf("%s\n", function->current_state->output);
}

// looks for the replacement rule of a character
char *find_successor(lsystem *lsys, char symbol)
{
	int i;
	for (i = 0; i < lsys->nrules; i++) {
		if (lsys->rules[i].symbol == symbol)
			return lsys->rules[i].successor;
	}
	return NULL;
}

// does a single derivation
char *one_derivation(char *src, lsystem *lsys)
{
	int i;
	int lg; // length
	long length = 0;
	char *successor;
	char *destination;
	char *aux;
	// computes the length of the string
	lg = strlen(src);
	for (i = 0; i < lg; i++) {
		successor = find_successor(lsys, src[i]);
		if (successor)
			length = length + strlen(successor);
		else
			length = length + 1;
	}
	// makes a new string
	destination = (char *)calloc(length + 1, sizeof(char));
	if (!destination)
		return NULL;
	aux = destination;
	for (i = 0; i < lg; i++) {
		// saves the successor
		successor = find_successor(lsys, src[i]);
		if (successor) {
			// if it has a rule
			strcpy(aux, successor);
			aux = aux + strlen(successor);
		} else {
			// if it doesn't have a rule
			*aux = src[i];
			aux++;
		}
	}
	return destination;
}

// now it derives multiple times
// for the DERIVE command
void execute_derive(int n, test *function)
{
	int i;
	char *current_str;
	char *copy;
	char *new_str;
	if (!function->current_state->lsys) {
		printf("No L-system loaded\n");
		return;
	}
	// starts with the axiom
	current_str = function->current_state->lsys->axiom;
	copy = (char *)calloc(strlen(current_str) + 1, sizeof(char));
	strcpy(copy, current_str);
	current_str = copy;
	// derives n times
	for (i = 0; i < n; i++) {
		new_str = one_derivation(current_str, function->current_state->lsys);
		if (!new_str) {
			free(current_str);
			return;
		}
		free(current_str);
		current_str = new_str;
	}
	printf("%s\n", current_str);
	free(current_str);
}

// ix is the starting x coordinate, iy is the starting y coordinate
// ll is the length of the line it draws, iangle is the starting angle
// angle is the rotation step it uses, n is the nr of derivations
// for the TURTLE command
void execute_turtle(test *function, double ix, double iy, double ll,
					  double iangle, double angle, int n, int r, int g, int b)
{
	int i;
	int length;
	int len; // length
	// xs and ys are the start points
	// xf and yf are the end points
	int xs, ys, xf, yf;
	char c;
	char *current_str;
	char *new_str;
	char *copy;
	double radians;
	double new_x, new_y;
	turtle_state tt;
	turtle_stack *stack; // a stack for [ and ]
	stack = NULL;
	if (!function->current_state->img) {
		printf("No image loaded\n");
		return;
	}
	if (!function->current_state->lsys) {
		printf("No L-system loaded\n");
		return;
	}
	save_undo(function); // saves before drawing
	// derives the string
	current_str = function->current_state->lsys->axiom;
	length = strlen(current_str) + 1;
	copy = (char *)calloc(length, sizeof(char));
	strcpy(copy, current_str);
	current_str = copy;
	for (i = 0; i < n; i++) {
		new_str = one_derivation(current_str, function->current_state->lsys);
		free(current_str);
		current_str = new_str;
	}
	// initializes the string
	tt.x = ix;
	tt.y = iy;
	tt.angle = iangle;
	// here it actually runs the turtle
	len = strlen(current_str);
	for (i = 0; i < len; i++) {
		c = current_str[i];
		if (c == 'F') { // draws the new line
			radians = radian(tt.angle);
			// uses sine and cosine for the angle
			new_x = tt.x + ll * cos(radians);
			new_y = tt.y + ll * sin(radians);
			xs = (int)round(tt.x);
			ys = (int)round(tt.y);
			xf = (int)round(new_x);
			yf = (int)round(new_y);
			draw_ln(function->current_state->img, xs, ys, xf, yf, r, g, b);
			tt.x = new_x;
			tt.y = new_y;
		} else if (c == '+') // rotates the angle to the left
			tt.angle = tt.angle + angle;
		else if (c == '-')  // rotates the angle to the right
			tt.angle = tt.angle - angle;
		else if (c == '[') // saves the position and the angle
			push_turtle_stack(&stack, tt);
		else if (c == ']') // goes back to the previous point
			tt = pop_turtle_stack(&stack);
	}
	// frees the memory
	while (stack)
		pop_turtle_stack(&stack);
	free(current_str);
	if (function->current_state->output)
		free(function->current_state->output);
	// prints the message
	function->current_state->output = (char *)calloc(50, sizeof(char));
	strcpy(function->current_state->output, "Drawing done");
	printf("Drawing done\n");
}

// a continuation of the turtle command from main
void helper_execute_turtle(test *function)
{
	// the n at the end of the variables means new
	// nn is the new n and so on
	int nn, rn, gn, bn;
	// xn is the new x and so on
	float xn, yn, dn, first_angle_n, angle_n;
	char *x, *y, *d;
	char *first_angle; // the first angle
	char *angle; // the angle that changes
	char *n, *r, *g, *b;
	// saves every piece of the turtle command in variables
	x = strtok(NULL, " ");
	y = strtok(NULL, " ");
	d = strtok(NULL, " ");
	first_angle = strtok(NULL, " ");
	angle = strtok(NULL, " ");
	n = strtok(NULL, " ");
	r = strtok(NULL, " ");
	g = strtok(NULL, " ");
	b = strtok(NULL, " ");
	// checks if they're ok
	if (!x || !y || !d || !first_angle || !angle || !n || !r || !g || !b) {
		printf("Invalid command\n");
		return;
	}
	// converts to int or float
	xn = atof(x);
	yn = atof(y);
	dn = atof(d);
	first_angle_n = atof(first_angle);
	angle_n = atof(angle);
	nn = atoi(n);
	rn = atoi(r);
	gn = atoi(g);
	bn = atoi(b);
	// here it actually executes the command
	execute_turtle(function, xn, yn, dn, first_angle_n, angle_n, nn, rn, gn, bn);
}

// it's for the bbx item of the font
// I made it because execute_font had too many lines honestly
void item_bbx(char *item, glyph *current_glyph)
{
	int byte_row; // octets per row
	int length;
	char *p;
	strtok(item, " ");
	p = strtok(NULL, " ");
	// converts from char to int
	if (p)
		current_glyph->bbw = atoi(p);
	p = strtok(NULL, " ");
	if (p)
		current_glyph->bbh = atoi(p);
	p = strtok(NULL, " ");
	if (p)
		current_glyph->bbxoff = atoi(p);
	p = strtok(NULL, " ");
	if (p)
		current_glyph->bbyoff = atoi(p);
	// computes the octets of a row
	byte_row = (current_glyph->bbw + 7) / 8;
	length = current_glyph->bbh * byte_row;
	current_glyph->bitmap = (unsigned char *)calloc(length, 1);
}

// it's for the endchar item of the font
// I made it because execute_font had too many lines
void item_endchar(font *new_font, glyph *new_glyph)
{
	// checks if it fits in a single byte
	if (new_glyph->char_code >= 0 && new_glyph->char_code < 256)
		new_font->chars[new_glyph->char_code] = new_glyph;
	else {
		if (new_glyph->bitmap)
			free(new_glyph->bitmap);
		free(new_glyph);
	}
}

// length and byte_row are the length and the octets per row
// len_msg is the length of the message, for allocating the output
// len_item is the length of the item, for allocating it
// c is for reading the string
// executes the FONT command
void execute_font(test *function, char *file_name)
{
	int i, length, byte_row, len_msg, len_item, c;
	char *item, aux[5000], *p;
	font *new_font;
	glyph *new_glyph = NULL;
	FILE *f;
	f = fopen(file_name, "r");
	if (!f) {
		printf("Failed to load %s\n", file_name);
		return;
	}
	save_undo(function); // saves before deleting
	if (function->current_state->current_font) {
		free_font(function->current_state->current_font);
		function->current_state->current_font = NULL;
	}
	new_font = (font *)calloc(1, sizeof(font));
	while (1) {
		item = (char *)calloc(1, 1);
		len_item = 0;
		c = fgetc(f);
		if (c == EOF) {
			free(item);
			break;
		}
		// reallocates because it doesn't know how long the strings can be
		while (c != EOF && c != '\n') {
			item = (char *)realloc(item, len_item + 2);
			item[len_item++] = (char)c; // grows for every character
			item[len_item] = '\0';
			c = fgetc(f);
		}
		// interprets every item
		if (strncmp(item, "FONT ", 5) == 0) { // reads the font name
			length = strlen(item + 5) + 1;
			new_font->char_name = (char *)calloc(length, sizeof(char));
			strcpy(new_font->char_name, item + 5);
		} else if (strncmp(item, "STARTCHAR", 9) == 0) // first character
			new_glyph = (glyph *)calloc(1, sizeof(glyph));
		else if (strncmp(item, "ENCODING", 8) == 0) { // finds the ascii code
			strtok(item, " ");
			p = strtok(NULL, " ");
			if (p)
				new_glyph->char_code = atoi(p);
		} else if (strncmp(item, "DWIDTH", 6) == 0) { // finds the spacing
			strtok(item, " ");
			p = strtok(NULL, " ");
			if (p)
				new_glyph->dwx = atoi(p);
			p = strtok(NULL, " ");
			if (p)
				new_glyph->dwy = atoi(p);
		} else if (strncmp(item, "BBX", 3) == 0) // finds the length and the width
			item_bbx(item, new_glyph);
		else if (strncmp(item, "BITMAP", 6) == 0) { // finds the pixel matrix
			byte_row = (new_glyph->bbw + 7) / 8; // computes the octets per row
			for (i = 0; i < new_glyph->bbh; i++) { // goes row by row
				fscanf(f, "%s", aux); // converts from base 16 to base 2
				hex_to_byte(aux, new_glyph->bitmap + (i * byte_row), byte_row);
			}
		} else if (strncmp(item, "ENDCHAR", 7) == 0) { // last character
			item_endchar(new_font, new_glyph);
			new_glyph = NULL;
		}
		free(item);
	}
	fclose(f);
	function->current_state->current_font = new_font;
	if (function->current_state->output)
		free(function->current_state->output);
	// I didn't write 23 directly so it's clearer for me why I used it
	// 'loaded ' = 7, ' (bitmap font '= 14, ')\0' = 2
	len_msg = 7 + strlen(file_name) + 14 + strlen(new_font->char_name) + 2;
	function->current_state->output = (char *)calloc(len_msg, sizeof(char));
	strcpy(function->current_state->output, "Loaded ");
	strcat(function->current_state->output, file_name);
	strcat(function->current_state->output, " (bitmap font ");
	strcat(function->current_state->output, new_font->char_name);
	strcat(function->current_state->output, ")");
	printf("%s\n", function->current_state->output);
}

// x and y are start_x and start_y
// txt is actually the string
// for the TYPE command
void execute_type(test *function, char *txt, int x, int y, int r, int g, int b)
{
	int i, j, k;
	int code;
	int pixel_x, pixel_y; // the pixels of x and y
	int byte_row; // octets per row
	int bit; // a single bit
	int helper; // to make the line shorter
	unsigned char byte; // a single byte
	glyph *char_glyph;
	ppmimage *img;
	font *current_font;
	img = function->current_state->img;
	current_font = function->current_state->current_font;
	if (!img) {
		printf("No image loaded\n");
		return;
	}
	if (!current_font) {
		printf("No font loaded\n");
		return;
	}
	// saves
	save_undo(function);
	for (k = 0; k < (int)strlen(txt); k++) {
		// takes the ascii code
		code = (unsigned char)txt[k];
		char_glyph = current_font->chars[code];
		// and draws the letter
		if (char_glyph) {
			// computes the octets per row
			byte_row = (char_glyph->bbw + 7) / 8;
			// goes through the bitmap
			for (i = 0; i < char_glyph->bbh; i++) {
				for (j = 0; j < char_glyph->bbw; j++) {
					// finds the byte
					// jumps to the right row and looks in the column
					byte = char_glyph->bitmap[i * byte_row + (j / 8)];
					// finds the bit
					// shifts the bit to the right
					bit = (byte >> (7 - (j % 8))) & 1;
					// if it has a pixel
					if (bit == 1) {
						// computes the x and y coordinates
						pixel_x = x + char_glyph->bbxoff + j;
						helper = char_glyph->bbh - 1 - i;
						pixel_y = y + char_glyph->bbyoff + helper;
						// and draws that pixel
						draw_pixel(img, pixel_x, pixel_y, r, g, b);
					}
				}
			}
		}
		// moves on to the next letter
		x = x + char_glyph->dwx;
		y = y + char_glyph->dwy;
	}
	if (function->current_state->output)
		free(function->current_state->output);
	function->current_state->output = (char *)calloc(50, sizeof(char));
	strcpy(function->current_state->output, "Text written");
	printf("%s\n", function->current_state->output);
}

// a kind of continuation of the type function
// but also to make it easier to call in main
void helper_execute_type(test *function)
{
	int pixel_x, pixel_y;
	int r, g, b;
	int length;
	char *first_quote, *second_quote;
	char *p;
	char *argument;
	char string[256];
	argument = strtok(NULL, "\n");
	if (!argument) {
		printf("Invalid command\n");
		return;
	}
	// looks for the first and the last quote
	first_quote = strchr(argument, '\"');
	if (first_quote)
		second_quote = strchr(first_quote + 1, '\"');
	else
		second_quote = NULL;
	if (!first_quote || !second_quote) {
		printf("Invalid command\n");
		return;
	}
	length = second_quote - (first_quote + 1);
	strncpy(string, first_quote + 1, length);
	string[length] = '\0';
	p = strtok(second_quote + 1, " ");
	// extracts the coordinates and the colors
	// and converts them to int
	if (!p) {
		printf("Invalid command\n");
		return;
	}
	pixel_x = atoi(p);
	p = strtok(NULL, " ");
	if (!p) {
		printf("Invalid command\n");
		return;
	}
	pixel_y = atoi(p);
	p = strtok(NULL, " ");
	if (!p) {
		printf("Invalid command\n");
		return;
	}
	r = atoi(p);
	p = strtok(NULL, " ");
	if (!p) {
		printf("Invalid command\n");
		return;
	}
	g = atoi(p);
	p = strtok(NULL, " ");
	if (!p) {
		printf("Invalid command\n");
		return;
	}
	b = atoi(p);
	// and executes the type command
	execute_type(function, string, pixel_x, pixel_y, r, g, b);
}

// for the bitcheck command
void execute_bitcheck(test *function)
{
	int bit;
	int bit_pos; // the position of the bit in the byte
	int nibble; // a piece of 4 bits
	int x, y;
	int row_nr; // so the row
	int color; // so which one of r g or b
	long i, j;
	long neg_bit; // the bit that can be confused with its negation, not byte
	long neg_byte; // the byte that contains that special bit
	long total_bits; // total nr of bits
	long total_octets; // total nr of octets
	long pixel;
	unsigned char r, g, b;
	unsigned char new_r, new_g, new_b;
	unsigned char *bit_str; // the big string of bits
	ppmimage *img;
	img = function->current_state->img;
	if (!img) {
		printf("No image loaded\n");
		return;
	}
	// computes the total nr of bits and octets
	bit_str = (unsigned char *)img->pixels;
	total_octets = (long)img->width * img->height * 3;
	total_bits = total_octets * 8;
	// goes bit by bit
	for (i = 0; i <= total_bits - 4; i++) {
		nibble = 0;
		// goes through just one nibble
		for (j = 0; j < 4; j++) {
			// looks for the position of the bit
			neg_byte = (i + j) / 8;
			bit_pos = 7 - ((i + j) % 8);
			// gets rid of all the bits on the right
			bit = (bit_str[neg_byte] >> bit_pos) & 1;
			// adds the bit to the nibble
			nibble = (nibble << 1) | bit;
		}
		// 0010 is 2 in base 10 and 1101 is 13 in base 10
		if (nibble == 2 || nibble == 13) {
			// looks for the problem bit
			neg_bit = i + 2;
			neg_byte = neg_bit / 8;
			bit_pos = 7 - (neg_bit % 8);
			// finds which pixel it is
			pixel = neg_byte / 3;
			// finds the color of the pixel
			color = neg_byte % 3;
			// computes the coordinates
			x = pixel % img->width;
			row_nr = pixel / img->width;
			y = img->height - 1 - row_nr;
			// makes copies of the colors
			r = img->pixels[pixel].r;
			g = img->pixels[pixel].g;
			b = img->pixels[pixel].b;
			new_r = r;
			new_g = g;
			new_b = b;
			// colors with the fixed bit, so the flipped one
			if (color == 0)
				new_r = r ^ (1 << bit_pos);
			else if (color == 1)
				new_g = g ^ (1 << bit_pos);
			else
				new_b = b ^ (1 << bit_pos);
			printf("Warning: pixel at (%d, %d) may be read as ", x, y);
			printf("(%d, %d, %d)\n", (int)new_r, (int)new_g, (int)new_b);
		}
	}
}

// I used octets instead of bytes in
// some places because honestly bytes sounds weird to me...
// where I used 1 in callocs it was to avoid coding style problems
// so that lines don't get too long
// and finally ...... the maaain
int main(void)
{
	int n;
	char aux[256], *command, *argument;
	test *function = NULL;
	ppmimage *image;
	allocate_memory(&function);
	if (!function) {
		printf("Memory allocation failed\n");
		return 1;
	}
	while (1) {
		// reads the commands
		if (!fgets(aux, 256, stdin))
			break;
		// removes the newline at the end
		if (strlen(aux) > 0 && aux[strlen(aux) - 1] == '\n')
			aux[strlen(aux) - 1] = '\0';
		if (strlen(aux) == 0)
			continue;
		// takes every command and executes it
		command = strtok(aux, " ");
		if (!command)
			continue;
		if (strcmp(command, "EXIT") == 0) {
			free_memory(function);
			break;
		} else if (strcmp(command, "UNDO") == 0) {
			execute_undo(function);
		} else if (strcmp(command, "REDO") == 0) {
			execute_redo(function);
		} else if (strcmp(command, "SAVE") == 0) {
			argument = strtok(NULL, " ");
			image = function->current_state->img;
			if (!argument)
				printf("Invalid command\n");
			else {
				if (!image)
					printf("No image loaded\n");
				else
					execute_save(argument, image);
			}
		} else if (strcmp(command, "LOAD") == 0) {
			argument = strtok(NULL, " ");
			if (!argument)
				printf("Invalid command\n");
			else
				execute_load(argument, function);
		} else if (strcmp(command, "LSYSTEM") == 0) {
			argument = strtok(NULL, " ");
			if (!argument)
				printf("Invalid command\n");
			else {
				execute_lsystem(argument, function);
			}
		} else if (strcmp(command, "DERIVE") == 0) {
			argument = strtok(NULL, " ");
			if (!argument)
				printf("Invalid command\n");
			else {
				n = atoi(argument);
				execute_derive(n, function);
			}
		} else if (strcmp(command, "TURTLE") == 0) {
			helper_execute_turtle(function);
		} else if (strcmp(command, "FONT") == 0) {
			argument = strtok(NULL, " ");
			if (!argument)
				printf("Invalid command\n");
			else
				execute_font(function, argument);
		} else if (strcmp(command, "TYPE") == 0) {
			helper_execute_type(function);
		} else if (strcmp(command, "BITCHECK") == 0)
			execute_bitcheck(function);
		else
			printf("Invalid command\n");
	}
	return 0;
}
