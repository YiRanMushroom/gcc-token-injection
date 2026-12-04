// Block expressions under -ftoken-injection: the value is a prvalue (not assignable, no address); a jump into a block expression is ill-formed; outside a function body a block expression is still an error
// { dg-do compile { target c++26 } }
// { dg-additional-options "-ftoken-injection -Wno-switch-unreachable" }

int i = ({ 1; });		// { dg-error "not allowed outside functions" }

void
f (int k)
{
  int a = 0;
  ({ a; }) = 5;			// { dg-error "lvalue required" }
  int *p = &({ a; });		// { dg-error "lvalue required" }
  (void) p;
  goto in;			// { dg-message "from here" }
  a = ({ in: 1; });		// { dg-error "jump to label" }
  switch (k)
    {
      a = ({ case 2: 3; });	// { dg-error "jump to case label|switch jumps into statement expression" }
    }
}
