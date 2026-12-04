// Hiding marker diagnostics: without `new' redeclaration stays an error; `new' on a function, a type, a parameter, a member, an extern or a namespace-scope variable is an error; a jump that bypasses a marked declaration with initialization is ill-formed as for any declaration
// { dg-do compile { target c++26 } }
// { dg-additional-options "-ftoken-injection -Wno-vexing-parse -Wno-switch-unreachable" }

int new g = 1;			// { dg-error "can only mark a variable" }

struct S
{
  int new m;			// { dg-error "can only mark a variable" }
};

void h (int new p);		// { dg-error "can only mark a variable" }

void
f (int n)
{
  int v = 1;
  int v = 2;			// { dg-error "redeclaration" }
  int n = 3;			// { dg-error "shadows a parameter" }
  int new fn ();		// { dg-error "can only mark a variable" }
  typedef int new T;		// { dg-error "can only mark a variable" }
  extern int new e;		// { dg-error "can only mark a variable" }
  if (int c = 1)
    {
      int c = 2;		// { dg-error "redeclaration" }
    }
  try {} catch (int new x) {}	// { dg-error "can only mark a variable" }
}

int
jumps (int k)
{
  int v = 0;
  goto skip;			// { dg-message "from here" }
  int new v = 1;		// { dg-message "crosses initialization" }
 skip:				// { dg-error "jump to label" }
  switch (k)
    {
      int new k = 2;		// { dg-message "crosses initialization" }
    case 1:			// { dg-error "jump to case label" }
      return k;
    }
  return v;
}
