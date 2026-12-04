/* Native libraries built from source for std::meta::native_call
   (-fnative-source=).
   Copyright (C) 2026 Free Software Foundation, Inc.

This file is part of GCC.

GCC is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 3, or (at your option)
any later version.

GCC is distributed in the hope that it will be useful, but
WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
General Public License for more details.

You should have received a copy of the GNU General Public License
along with GCC; see the file COPYING3.  If not see
<http://www.gnu.org/licenses/>.  */

/* The compiler compiles the native sources of a translation unit itself,
   with its own driver (COLLECT_GCC, never a g++ from PATH), and keeps the
   results in a content-addressed cache shared by every translation unit
   and project (contrib/token-injection/NATIVE-CACHE.md):

     <cache>/manifest/<source key>   one line per object built from that
				     source: the object key, then the
				     headers it included with their content
				     hashes
     <cache>/obj/<object key>.o      the objects
     <cache>/lib/<library key>.so    the libraries
     <cache>/lock/<key>.lock         a build in progress
     <cache>/tmp/                    files being written

   source key  = md5 (compiler identity, options, source content)
   object key  = md5 (source key, every included header and its content)
   library key = md5 (compiler identity, sorted object keys, link options)

   Keys never involve the translation unit or the path of the source.  A
   lookup hashes the source and the headers recorded in its manifest (one
   pass, no compile).  Missing objects are compiled at once, up to
   -fnative-jobs= (default: the number of processors), each to a temporary
   file renamed into place; a compiler that finds the lock of a build of
   the same source waits for it and takes its result.  */

#define INCLUDE_STRING
#define INCLUDE_VECTOR
#define INCLUDE_ALGORITHM
#define INCLUDE_MAP
#include "config.h"
#include "system.h"
#include "coretypes.h"
#include "cp-tree.h"
#include "diagnostic-core.h"
#include "intl.h"
#include "md5.h"
#include "version.h"
#include "native-build.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
/* system.h maps mkdir (a, b) to mkdir (a) on mingw; <direct.h> declares
   mkdir itself.  Only _mkdir is used here.  */
#undef mkdir
#include <direct.h>
#endif

namespace {

/* MD5 of a series of pieces, as 32 hex digits.  */

class hasher
{
  md5_ctx m_ctx;

public:
  hasher () { md5_init_ctx (&m_ctx); }
  void add (const std::string &s)
  {
    md5_process_bytes (s.data (), s.size (), &m_ctx);
    char sep = '\0';
    md5_process_bytes (&sep, 1, &m_ctx);
  }
  std::string hex ()
  {
    unsigned char d[16];
    md5_finish_ctx (&m_ctx, d);
    char b[33];
    for (int i = 0; i < 16; ++i)
      sprintf (b + 2 * i, "%02x", d[i]);
    return std::string (b, 32);
  }
};

bool
read_file (const std::string &path, std::string &out)
{
  FILE *f = fopen (path.c_str (), "rb");
  if (!f)
    return false;
  out.clear ();
  char buf[65536];
  size_t n;
  while ((n = fread (buf, 1, sizeof buf, f)) > 0)
    out.append (buf, n);
  fclose (f);
  return true;
}

bool
file_exists (const std::string &path)
{
  struct stat st;
  return stat (path.c_str (), &st) == 0;
}

/* The content hashes of files, computed once per compilation.  */

std::map<std::string, std::string> content_hashes;

std::string
content_hash (const std::string &path)
{
  auto it = content_hashes.find (path);
  if (it != content_hashes.end ())
    return it->second;
  std::string c, h;
  if (read_file (path, c))
    {
      hasher x;
      x.add (c);
      h = x.hex ();
    }
  content_hashes[path] = h;
  return h;
}

void
make_dir (const std::string &dir)
{
#ifdef _WIN32
  _mkdir (dir.c_str ());
#else
  mkdir (dir.c_str (), 0777);
#endif
}

void
make_dirs (const std::string &dir)
{
  for (size_t i = 1; i <= dir.size (); ++i)
    if (i == dir.size () || dir[i] == '/' || dir[i] == '\\')
      make_dir (dir.substr (0, i));
}

void
sleep_briefly ()
{
#ifdef _WIN32
  Sleep (50);
#else
  usleep (50000);
#endif
}

/* The directory of the cache, absolute (the library is loaded by its
   path).  */

std::string
absolute (const std::string &path)
{
  if (IS_ABSOLUTE_PATH (path.c_str ()))
    return path;
  return std::string (getpwd ()) + "/" + path;
}

std::string
cache_root ()
{
  std::string base;
  if (native_cache_dir)
    return absolute (native_cache_dir);
#ifdef _WIN32
  if (const char *d = getenv ("LOCALAPPDATA"))
    base = d;
#else
  if (const char *d = getenv ("XDG_CACHE_HOME"))
    base = d;
  else if (const char *h = getenv ("HOME"))
    base = std::string (h) + "/.cache";
#endif
  if (base.empty ())
    base = ".";
  return absolute (base + "/gtl-native");
}

/* What identifies this compiler: its version and its binaries (path, size,
   time), so that a rebuilt compiler does not reuse old objects.  */

std::string
compiler_identity ()
{
  std::string id = version_string;
  auto add_file = [&] (const char *path) {
    struct stat st;
    if (path && stat (path, &st) == 0)
      id += std::string ("|") + path + ":" + std::to_string (st.st_size)
	    + ":" + std::to_string ((long long) st.st_mtime);
  };
  add_file (getenv ("COLLECT_GCC"));
#ifdef _WIN32
  char exe[MAX_PATH];
  if (GetModuleFileNameA (NULL, exe, sizeof exe))
    add_file (exe);
#else
  char exe[4096];
  ssize_t n = readlink ("/proc/self/exe", exe, sizeof exe - 1);
  if (n > 0)
    {
      exe[n] = '\0';
      add_file (exe);
    }
#endif
  return id;
}

/* The options of the driver's command line (COLLECT_GCC_OPTIONS) that the
   native compile needs too, so that it finds the same headers, libraries
   and compiler parts: -B, -nostdinc, -nostdinc++, -I, -isystem, -iquote,
   -L.  With DIAGNOSTICS, the options of the diagnostic format instead
   (-fdiagnostics-*, -fno-diagnostics-*, -fmessage-length=), so that the
   native compiler's diagnostics, shown in this compiler's, look the same;
   they do not change the object and are not part of its key.  */

std::vector<std::string>
passthrough_options (bool diagnostics = false)
{
  std::vector<std::string> words, out;
  const char *s = getenv ("COLLECT_GCC_OPTIONS");
  if (!s)
    return out;
  /* A long value is spilled by the driver to a response file, written by
     writeargv: COLLECT_GCC_OPTIONS=@<file>.  */
  std::string spilled;
  if (s[0] == '@')
    {
      if (read_file (s + 1, spilled))
	if (char **av = buildargv (spilled.c_str ()))
	  {
	    for (char **a = av; *a; ++a)
	      words.push_back (*a);
	    freeargv (av);
	  }
      s = "";
    }
  /* 'a' 'b' ..., a quote inside written '\''.  */
  std::string cur;
  bool in = false, have = false;
  for (const char *p = s; *p; ++p)
    if (in)
      {
	if (*p == '\'')
	  in = false;
	else
	  cur += *p;
      }
    else if (*p == '\'')
      in = have = true;
    else if (p[0] == '\\' && p[1] == '\'')
      {
	cur += '\'';
	++p;
      }
    else if (*p == ' ')
      {
	if (have)
	  words.push_back (cur);
	cur.clear ();
	have = false;
      }
  if (have)
    words.push_back (cur);
  for (size_t i = 0; i < words.size (); ++i)
    {
      const std::string &w = words[i];
      if (diagnostics)
	{
	  if (w.compare (0, 14, "-fdiagnostics-") == 0
	      || w.compare (0, 17, "-fno-diagnostics-") == 0
	      || w.compare (0, 17, "-fmessage-length=") == 0)
	    out.push_back (w);
	  continue;
	}
      bool sep = (w == "-B" || w == "-I" || w == "-isystem" || w == "-iquote"
		  || w == "-L");
      if (sep && i + 1 < words.size ())
	{
	  out.push_back (w);
	  out.push_back (words[++i]);
	}
      else if (w == "-nostdinc" || w == "-nostdinc++"
	       || w.compare (0, 2, "-B") == 0 || w.compare (0, 2, "-I") == 0
	       || w.compare (0, 8, "-isystem") == 0
	       || w.compare (0, 7, "-iquote") == 0
	       || w.compare (0, 2, "-L") == 0)
	out.push_back (w);
    }
  return out;
}

/* The words of OPTIONS (white space separates; '...' and "..." group).  */

std::vector<std::string>
split_options (const std::string &options)
{
  std::vector<std::string> out;
  std::string cur;
  bool have = false;
  char quote = 0;
  for (char c : options)
    if (quote)
      {
	if (c == quote)
	  quote = 0;
	else
	  cur += c;
      }
    else if (c == '\'' || c == '"')
      quote = c, have = true;
    else if (c == ' ' || c == '\t' || c == '\n')
      {
	if (have)
	  out.push_back (cur);
	cur.clear ();
	have = false;
      }
    else
      cur += c, have = true;
  if (have)
    out.push_back (cur);
  return out;
}

/* The prerequisites of the depfile PATH after the first (the source).  */

std::vector<std::string>
read_depfile (const std::string &path)
{
  std::vector<std::string> out;
  std::string d;
  if (!read_file (path, d))
    return out;
  size_t colon = d.find (": ");
  if (colon == std::string::npos)
    return out;
  std::string cur;
  bool first = true;
  for (size_t i = colon + 2; i < d.size (); ++i)
    {
      char c = d[i];
      if (c == '\\' && i + 1 < d.size () && d[i + 1] == '\n')
	{
	  ++i;
	  c = ' ';
	}
      else if (c == '\\' && i + 1 < d.size () && d[i + 1] == ' ')
	{
	  cur += ' ';
	  ++i;
	  continue;
	}
      if (c == ' ' || c == '\n' || c == '\t' || c == '\r')
	{
	  if (!cur.empty ())
	    {
	      if (!first)
		out.push_back (cur);
	      first = false;
	    }
	  cur.clear ();
	  /* Phony targets of -MP would follow a blank line; there are
	     none.  */
	}
      else
	cur += c;
    }
  if (!cur.empty () && !first)
    out.push_back (cur);
  return out;
}

/* Locks: a file created exclusively; one older than ten minutes is left
   by a compiler that died and is taken over.  */

bool
try_lock (const std::string &path)
{
  for (int attempt = 0; attempt < 2; ++attempt)
    {
      int fd = open (path.c_str (), O_CREAT | O_EXCL | O_WRONLY, 0666);
      if (fd >= 0)
	{
	  close (fd);
	  return true;
	}
      struct stat st;
      if (stat (path.c_str (), &st) == 0 && time (NULL) - st.st_mtime > 600)
	unlink (path.c_str ());
      else
	return false;
    }
  return false;
}

/* Wait until the lock PATH is gone (at most ten minutes).  */

void
wait_for_lock (const std::string &path)
{
  time_t start = time (NULL);
  while (file_exists (path) && time (NULL) - start < 600)
    sleep_briefly ();
}

/* Move FROM to TO, which may exist already with the same content (another
   compiler built it too).  */

bool
move_into_place (const std::string &from, const std::string &to)
{
  if (rename (from.c_str (), to.c_str ()) == 0)
    return true;
  bool there = file_exists (to);
  unlink (from.c_str ());
  return there;
}

/* A child process (a compile or a link), its output in a file.  */

struct job
{
  struct pex_obj *px = NULL;
  std::string output;
};

bool
start_job (job &j, const std::vector<std::string> &args,
	   const std::string &output, std::string &why)
{
  std::vector<char *> argv;
  for (const std::string &a : args)
    argv.push_back (const_cast<char *> (a.c_str ()));
  argv.push_back (NULL);
  j.output = output;
  j.px = pex_init (0, "native", NULL);
  int err = 0;
  const char *msg = pex_run (j.px, PEX_LAST | PEX_SEARCH
				     | PEX_STDERR_TO_STDOUT,
			     argv[0], argv.data (), output.c_str (), NULL,
			     &err);
  if (msg)
    {
      why = std::string (msg) + (err ? std::string (": ") + xstrerror (err)
				 : std::string ());
      pex_free (j.px);
      j.px = NULL;
      return false;
    }
  return true;
}

/* Wait for J: whether it succeeded; its output in TEXT.  */

bool
finish_job (job &j, std::string &text)
{
  int status = 1;
  bool ok = pex_get_status (j.px, 1, &status) && WIFEXITED (status)
	    && WEXITSTATUS (status) == 0;
  pex_free (j.px);
  j.px = NULL;
  read_file (j.output, text);
  unlink (j.output.c_str ());
  while (!text.empty () && ISSPACE (text.back ()))
    text.pop_back ();
  return ok;
}

unsigned
job_count ()
{
  if (flag_native_jobs > 0)
    return flag_native_jobs;
#ifdef _WIN32
  SYSTEM_INFO si;
  GetSystemInfo (&si);
  return si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1;
#elif defined (_SC_NPROCESSORS_ONLN)
  long n = sysconf (_SC_NPROCESSORS_ONLN);
  return n > 0 ? n : 1;
#else
  return 1;
#endif
}

/* The driver to compile and link with, or NULL (reported at LOC).  */

const char *
driver (location_t loc)
{
  const char *d = getenv ("COLLECT_GCC");
  if (!d)
    error_at (loc, "cannot build the files of %<-fnative-source=%>: the "
	      "compiler driver is not known (%<COLLECT_GCC%> is not set; "
	      "compile through the driver)");
  return d;
}

/* What every native compile and link gets: the options passed on from the
   driver's command line, then the options for native code.  */

std::vector<std::string>
base_options (bool link)
{
  std::vector<std::string> v = passthrough_options ();
  if (link)
    {
      v.push_back ("-shared");
      v.push_back ("-fPIC");
    }
  else
    for (const char *o : { "-std=c++26", "-freflection", "-ftoken-injection",
			   "-fmetaclass", "-ftoken-reflections", "-fPIC",
			   "-DTOKEN_INJECTION_RUNTIME" })
      v.push_back (o);
  return v;
}

std::string
join (const std::vector<std::string> &v)
{
  std::string s;
  for (const std::string &w : v)
    s += w + '\n';
  return s;
}

/* The key of the object recorded in the manifest of SRC_KEY whose headers
   still have the recorded contents, or "".  */

std::string
lookup_object (const std::string &root, const std::string &src_key)
{
  std::string m;
  if (!read_file (root + "/manifest/" + src_key, m))
    return "";
  size_t pos = 0;
  while (pos < m.size ())
    {
      size_t nl = m.find ('\n', pos);
      if (nl == std::string::npos)
	nl = m.size ();
      std::string line = m.substr (pos, nl - pos);
      pos = nl + 1;
      std::vector<std::string> f;
      size_t a = 0;
      while (a <= line.size ())
	{
	  size_t t = line.find ('\t', a);
	  if (t == std::string::npos)
	    t = line.size ();
	  f.push_back (line.substr (a, t - a));
	  a = t + 1;
	}
      if (f.empty () || f[0].size () != 32 || f.size () % 2 != 1)
	continue;
      bool ok = file_exists (root + "/obj/" + f[0] + ".o");
      for (size_t i = 1; ok && i + 1 < f.size (); i += 2)
	ok = content_hash (f[i]) == f[i + 1];
      if (ok)
	return f[0];
    }
  return "";
}

/* Record in the manifest of SRC_KEY that OBJ_KEY was built with the headers
   DEPS; the object key.  */

std::string
record_object (const std::string &root, const std::string &src_key,
	       const std::vector<std::string> &deps)
{
  hasher h;
  h.add (src_key);
  std::string line;
  for (const std::string &d : deps)
    {
      std::string c = content_hash (d);
      h.add (d);
      h.add (c);
      line += '\t' + d + '\t' + c;
    }
  std::string key = h.hex ();
  line = key + line + '\n';
  int fd = open ((root + "/manifest/" + src_key).c_str (),
		 O_WRONLY | O_CREAT | O_APPEND, 0666);
  if (fd >= 0)
    {
      /* One write: lines of concurrent compilers do not interleave.  */
      ssize_t n = write (fd, line.data (), line.size ());
      (void) n;
      close (fd);
    }
  return key;
}

const char *
lib_suffix ()
{
#ifdef _WIN32
  return ".dll";
#else
  return ".so";
#endif
}

} // anon namespace

bool
native_build_objects (location_t loc, const std::vector<std::string> &sources,
		      const std::string &options,
		      std::vector<std::string> &objects,
		      std::vector<std::string> &keys)
{
  const char *drv = driver (loc);
  if (!drv)
    return false;
  std::string root = cache_root ();
  for (const char *d : { "/manifest", "/obj", "/lib", "/lock", "/tmp" })
    make_dirs (root + d);

  std::vector<std::string> opts = base_options (false);
  for (const std::string &o : split_options (options))
    opts.push_back (o);
  std::string identity = compiler_identity ();
  std::string opt_key = join (opts);
  std::vector<std::string> diag = passthrough_options (true);

  size_t n = sources.size ();
  std::vector<std::string> paths (n), src_keys (n);
  objects.assign (n, "");
  keys.assign (n, "");
  for (size_t i = 0; i < n; ++i)
    {
      paths[i] = absolute (sources[i]);
      std::string content;
      if (!read_file (paths[i], content))
	{
	  error_at (loc, "cannot read the native source %qs: %m",
		    sources[i].c_str ());
	  return false;
	}
      hasher h;
      h.add (identity);
      h.add (opt_key);
      h.add (content);
      src_keys[i] = h.hex ();
    }

  /* Found in the cache, built by this compiler, or being built by another
     one.  */
  std::vector<size_t> mine, theirs;
  for (size_t i = 0; i < n; ++i)
    {
      keys[i] = lookup_object (root, src_keys[i]);
      if (!keys[i].empty ())
	{
	  if (flag_native_source_verbose)
	    inform (loc, "native source %qs: found in the cache",
		    sources[i].c_str ());
	}
      else if (try_lock (root + "/lock/" + src_keys[i] + ".lock"))
	mine.push_back (i);
      else
	theirs.push_back (i);
    }

  bool ok = true;
  auto build = [&] (const std::vector<size_t> &which) {
    unsigned jobs = job_count ();
    for (size_t b = 0; b < which.size (); b += jobs)
      {
	size_t e = std::min (which.size (), (size_t) (b + jobs));
	std::vector<job> js (e - b);
	std::vector<bool> started (e - b);
	std::string tag = "." + std::to_string ((long) getpid ());
	for (size_t k = b; k < e; ++k)
	  {
	    size_t i = which[k];
	    std::string tmp = root + "/tmp/" + src_keys[i] + tag;
	    std::vector<std::string> args { drv };
	    args.insert (args.end (), opts.begin (), opts.end ());
	    args.insert (args.end (), diag.begin (), diag.end ());
	    for (const char *a : { "-c", "-MD", "-MF" })
	      args.push_back (a);
	    args.push_back (tmp + ".d");
	    args.push_back (paths[i]);
	    args.push_back ("-o");
	    args.push_back (tmp + ".o");
	    if (flag_native_source_verbose)
	      {
		std::string cmd;
		for (const std::string &w : args)
		  cmd += (cmd.empty () ? "" : " ") + w;
		inform (loc, "native source %qs: compiling: %s",
			sources[i].c_str (), cmd.c_str ());
	      }
	    std::string why;
	    started[k - b] = start_job (js[k - b], args, tmp + ".out", why);
	    if (!started[k - b])
	      {
		error_at (loc, "cannot run %qs to compile the native source "
			  "%qs: %s", drv, sources[i].c_str (), why.c_str ());
		ok = false;
	      }
	  }
	for (size_t k = b; k < e; ++k)
	  {
	    size_t i = which[k];
	    std::string tmp = root + "/tmp/" + src_keys[i] + tag;
	    std::string lock = root + "/lock/" + src_keys[i] + ".lock";
	    if (!started[k - b])
	      {
		unlink (lock.c_str ());
		continue;
	      }
	    std::string text;
	    if (!finish_job (js[k - b], text))
	      {
		error_at (loc, "the native source %qs does not compile",
			  sources[i].c_str ());
		inform (loc, "the native compiler said: %s", text.c_str ());
		ok = false;
	      }
	    else
	      {
		std::vector<std::string> deps = read_depfile (tmp + ".d");
		std::string key = record_object (root, src_keys[i], deps);
		if (move_into_place (tmp + ".o", root + "/obj/" + key + ".o"))
		  keys[i] = key;
		else
		  {
		    error_at (loc, "cannot store the object of the native "
			      "source %qs in %qs: %m", sources[i].c_str (),
			      root.c_str ());
		    ok = false;
		  }
	      }
	    unlink ((tmp + ".d").c_str ());
	    unlink ((tmp + ".o").c_str ());
	    unlink (lock.c_str ());
	  }
      }
  };
  build (mine);

  /* The builds of other compilers: wait, then take the result, or build
     it here if they failed.  */
  std::vector<size_t> again;
  for (size_t i : theirs)
    {
      wait_for_lock (root + "/lock/" + src_keys[i] + ".lock");
      keys[i] = lookup_object (root, src_keys[i]);
      if (keys[i].empty ())
	{
	  if (try_lock (root + "/lock/" + src_keys[i] + ".lock"))
	    again.push_back (i);
	  else
	    {
	      error_at (loc, "the native source %qs is locked by another "
			"compiler", sources[i].c_str ());
	      ok = false;
	    }
	}
      else if (flag_native_source_verbose)
	inform (loc, "native source %qs: built by another compiler",
		sources[i].c_str ());
    }
  build (again);

  for (size_t i = 0; i < n; ++i)
    if (!keys[i].empty ())
      objects[i] = root + "/obj/" + keys[i] + ".o";
  return ok;
}

std::string
native_build_library (location_t loc, const std::vector<std::string> &objects,
		      const std::vector<std::string> &keys,
		      const std::string &options)
{
  const char *drv = driver (loc);
  if (!drv)
    return "";
  std::string root = cache_root ();
  std::vector<std::string> opts = base_options (true);
  for (const std::string &o : split_options (options))
    opts.push_back (o);
  std::vector<std::string> sorted = keys;
  std::sort (sorted.begin (), sorted.end ());
  hasher h;
  h.add (compiler_identity ());
  h.add (join (sorted));
  h.add (join (opts));
  std::string key = h.hex ();
  std::string lib = root + "/lib/" + key + lib_suffix ();
  std::string lock = root + "/lock/" + key + ".lock";
  for (int attempt = 0; attempt < 2; ++attempt)
    {
      if (file_exists (lib))
	{
	  if (flag_native_source_verbose)
	    inform (loc, "native library %qs: found in the cache", lib.c_str ());
	  return lib;
	}
      if (try_lock (lock))
	break;
      wait_for_lock (lock);
    }
  std::string tmp = root + "/tmp/" + key + "." + std::to_string ((long) getpid ());
  std::vector<std::string> args { drv };
  args.insert (args.end (), opts.begin (), opts.end ());
  args.insert (args.end (), objects.begin (), objects.end ());
  args.push_back ("-o");
  args.push_back (tmp + lib_suffix ());
  if (flag_native_source_verbose)
    inform (loc, "native library %qs: linking", lib.c_str ());
  job j;
  std::string why, text;
  bool ok = start_job (j, args, tmp + ".out", why);
  if (!ok)
    error_at (loc, "cannot run %qs to link the native library: %s", drv,
	      why.c_str ());
  else if (!finish_job (j, text))
    {
      error_at (loc, "the native library of %<-fnative-source=%> does not "
		"link");
      inform (loc, "the linker said: %s", text.c_str ());
      ok = false;
    }
  else if (!move_into_place (tmp + lib_suffix (), lib))
    {
      error_at (loc, "cannot store the native library in %qs: %m",
		root.c_str ());
      ok = false;
    }
  unlink ((tmp + lib_suffix ()).c_str ());
  unlink (lock.c_str ());
  return ok ? lib : "";
}

std::string
native_source_library (location_t loc)
{
  std::vector<std::string> sources (native_sources.begin (),
				    native_sources.end ());
  std::vector<std::string> objects, keys;
  if (!native_build_objects (loc, sources, native_source_options, objects,
			     keys))
    return "";
  return native_build_library (loc, objects, keys, native_source_options);
}
