// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fnative-macro-path=/nonexistent/tin-dir" }

// The error is located at the module, imported here.
import natmod2;
// { dg-regexp "natmod2: error: module 'natmod2' requires the native macro library 'tinmods2' \\('libtinmods2.so'\\), which was not found\n" }
// { dg-regexp "natmod2: note: searched: /nonexistent/tin-dir, gcm.cache/\n" }
