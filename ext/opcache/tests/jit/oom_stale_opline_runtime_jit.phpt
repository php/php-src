--TEST--
JIT: OOM during first-exec compilation must not read a stale opline
--EXTENSIONS--
opcache
--SKIPIF--
<?php
if (getenv("USE_ZEND_ALLOC") === "0") die("skip Zend MM disabled");
if (PHP_INT_SIZE != 8) die("skip the VM stack layout below assumes 64-bit");
if ((opcache_get_status()['jit']['on'] ?? false) === false) die('skip JIT is not available');
?>
--INI--
memory_limit=8M
opcache.enable_cli=1
opcache.jit=1215
--FILE--
<?php
// Eval'd code is not JIT-compiled, so the function has to come from a file
$file = __DIR__ . '/oom_stale_opline_runtime_jit.inc';
file_put_contents($file, "<?php\nfunction test(\$a) {\n" . str_repeat("    \$a += 1;\n", 500) . "    return \$a;\n}\n");
include $file;

// Leave ~1M below the limit so JIT compilation of test() exceeds it
$ballast = str_repeat('x', 8 * 1024 * 1024 - memory_get_usage(true) - 1024 * 1024);

// The 4th argument lands in the VM stack slot later used as EX(opline) of test()
$bogus_opline = 1;
$unused = max(0, 0, 0, $bogus_opline);
$unused = max(0, 0, test(1));
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/oom_stale_opline_runtime_jit.inc');
?>
--EXPECTF--
Fatal error: Allowed memory size of %d bytes exhausted%S(tried to allocate %d bytes) in %soom_stale_opline_runtime_jit.inc on line %r(2|3)%r
