// Hiding marker and -Wshadow: unmarked shadowing still warns; a marked declaration says it means to hide and does not
// { dg-do compile { target c++26 } }
// { dg-additional-options "-ftoken-injection -Wshadow" }

int glob;

void
f (int p)
{
  int x = p;			// { dg-message "shadowed declaration" }
  {
    int x = 1;			// { dg-warning "shadows a previous local" }
    (void) x;
  }
  {
    int new x = x + 1;		// no warning
    int new p = p;		// no warning
    int new glob = 0;		// no warning
    (void) x; (void) p; (void) glob;
  }
}
