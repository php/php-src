--TEST--
stream_copy_to_stream() with a file larger than 2 GiB on 32-bit platforms
--SKIPIF--
<?php
if (getenv("SKIP_SLOW_TESTS")) die("skip slow test");
if (PHP_INT_SIZE !== 4) die("skip this test is for 32bit platforms only");
if (PHP_OS_FAMILY === "Windows") die("skip not for Windows");
/* Platforms without LFS (e.g. x32) cannot open files above 2 GiB at all. */
exec("truncate -s 4294967296 " . escapeshellarg(__DIR__ . "/s32open_b_probe.bin"), $o, $st);
if ($st !== 0) die("skip truncate not supported");
$h = @fopen(__DIR__ . "/s32open_b_probe.bin", "rb");
@unlink(__DIR__ . "/s32open_b_probe.bin");
if ($h === false) die("skip fopen() of files above 2 GiB fails on this platform (EOVERFLOW)");
if (disk_free_space(__DIR__) < 6.5 * 1024 * 1024 * 1024) die("skip insufficient disk space");
exec("fallocate -l 4096 " . escapeshellarg(__DIR__ . "/sc2g32_probe.bin"), $o, $st);
@unlink(__DIR__ . "/sc2g32_probe.bin");
if ($st !== 0) die("skip fallocate() not supported");
?>
--CONFLICTS--
all
--FILE--
<?php
$src = __DIR__ . "/sc2g32_src.bin";
$dst = __DIR__ . "/sc2g32_dst.bin";
@unlink($src);
@unlink($dst);

/* 2^31 + 512 MiB: after copy_file_range() has copied the first 2^31-1 bytes,
 * the mmap chunk loop still has to map a full 512 MiB chunk starting beyond
 * the 32-bit stream position limit. */
$size = 2147483648.0 + 536870912.0;

exec("fallocate -l " . sprintf("%.0f", $size - 16384) . " " . escapeshellarg($src), $o, $st);
if ($st !== 0) die("fallocate failed");

/* Distinctive markers, without seeking past 2^31-1. */
$fp = fopen($src, "r+b");
fwrite($fp, str_repeat("H", 4096));
fseek($fp, 2147479552, SEEK_SET);
fwrite($fp, str_repeat("B", 4095));
fclose($fp);
$fp = fopen($src, "ab");
fwrite($fp, str_repeat("T", 16384));
fclose($fp);

$in = fopen($src, "rb");
$out = fopen($dst, "xb");
/* the int return wraps modulo 2^32 for sizes above 2^31-1 */
var_dump(stream_copy_to_stream($in, $out));
fclose($in);
fclose($out);

clearstatcache();
printf("dst size: %.0f\n", (float)sprintf("%u", filesize($dst)));
printf("src size: %.0f\n", (float)sprintf("%u", filesize($src)));

/* sequential byte-by-chunk compare of the whole pair */
$a = fopen($src, "rb");
$b = fopen($dst, "rb");
$ok = true;
while (true) {
    $x = fread($a, 0x400000);
    $y = fread($b, 0x400000);
    if ($x !== $y) {
        $ok = false;
        break;
    }
    if ($x === "") {
        break;
    }
}
fclose($a);
fclose($b);
echo $ok ? "contents identical" : "contents differ", "\n";
?>
--CLEAN--
<?php
@unlink(__DIR__ . "/sc2g32_src.bin");
@unlink(__DIR__ . "/sc2g32_dst.bin");
?>
--EXPECT--
int(-1610612736)
dst size: 2684354560
src size: 2684354560
contents identical
