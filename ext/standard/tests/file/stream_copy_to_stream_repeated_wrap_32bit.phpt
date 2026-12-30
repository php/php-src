--TEST--
repeated stream_copy_to_stream() calls traversing 2^32 bytes on 32-bit platforms
--SKIPIF--
<?php
if (getenv("SKIP_SLOW_TESTS")) die("skip slow test");
if (PHP_INT_SIZE !== 4) die("skip this test is for 32bit platforms only");
if (PHP_OS_FAMILY === "Windows") die("skip not for Windows");
/* Platforms without LFS (e.g. x32) cannot open files above 2 GiB at all. */
exec("truncate -s 4294967296 " . escapeshellarg(__DIR__ . "/s32open_d_probe.bin"), $o, $st);
if ($st !== 0) die("skip truncate not supported");
$h = @fopen(__DIR__ . "/s32open_d_probe.bin", "rb");
@unlink(__DIR__ . "/s32open_d_probe.bin");
if ($h === false) die("skip fopen() of files above 2 GiB fails on this platform (EOVERFLOW)");
if (disk_free_space(__DIR__) < 5 * 1024 * 1024 * 1024) die("skip insufficient disk space");
exec("truncate -s 4096 " . escapeshellarg(__DIR__ . "/s32rep_probe.bin"), $o, $st);
@unlink(__DIR__ . "/s32rep_probe.bin");
if ($st !== 0) die("skip truncate not supported");
?>
--CONFLICTS--
all
--FILE--
<?php
$file = __DIR__ . "/s32rep.bin";
@unlink($file);

/* The marker beyond the 2 GiB mark is appended after making the file sparse,
 * because userland fseek() cannot reach offsets >= 2^31 on 32-bit builds. */
file_put_contents($file, str_repeat("HEAD", 1024));
exec("truncate -s 4294967296 " . escapeshellarg($file), $o, $st);
if ($st !== 0) die("truncate failed");
file_put_contents($file, str_repeat("TAIL", 4096), FILE_APPEND);

$in = fopen($file, "rb");

/* 1024 bounded copies of 4 MiB each traverse exactly 2^32 bytes; halfway the
 * 32-bit stream position wraps and must not be used to place mmap chunks. */
ob_start(function () { return ''; }, 1);
$out = fopen("php://output", "wb");
for ($i = 0; $i < 1024; $i++) {
    if (stream_copy_to_stream($in, $out, 4194304) !== 4194304) {
        die("copy failed at call $i\n");
    }
}
ob_end_clean();

$copy = fopen("php://memory", "wb");
var_dump(stream_copy_to_stream($in, $copy, 16384));
rewind($copy);
echo stream_get_contents($copy) === str_repeat("TAIL", 4096)
    ? "TAIL ok" : "TAIL corrupted", "\n";
?>
--CLEAN--
<?php
@unlink(__DIR__ . "/s32rep.bin");
?>
--EXPECT--
int(16384)
TAIL ok
