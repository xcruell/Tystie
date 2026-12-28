#include <stdio.h>
#define LIMIT 10

/* A comment
   over two lines. */
struct point { int x, y; };

static double area(const struct point *p)
{
    return 0.5 * p->x * p->y; // half
}

int main(void)
{
    char name[] = "Tystie\n";
    for (size_t i = 0; i < LIMIT; ++i)
    {
        printf("%s %c", name, 'x');
    }
    return 0;
}
