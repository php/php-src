--TEST--
GHSA-8w5p-3fr7-83xp (a libc that accepts any trail byte and its shell read the same characters)
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') die('skip not for Windows');
if (!setlocale(LC_CTYPE, 'ja_JP.eucJP', 'ja_JP.EUC-JP')) die('skip ja_JP.eucJP locale not available');
if (!setlocale(LC_CTYPE, 'zh_CN.GBK', 'zh_CN.gbk')) die('skip zh_CN.GBK locale not available');
if (!is_executable('/bin/bash')) die('skip /bin/bash not available');
if (escapeshellcmd("\x81\x7f") !== "\x81\x7f") die('skip libc validates GBK trail bytes');
?>
--FILE--
<?php
function run(string $locale, string $cmd): void
{
    $proc = proc_open(['/bin/bash', '-c', $cmd], [1 => ['pipe', 'w']], $pipes, null, ['LC_ALL' => $locale]);
    echo bin2hex(stream_get_contents($pipes[1])), "\n";
    fclose($pipes[1]);
    proc_close($proc);
}

/* The digit is a trail byte for bash too, so nothing can be put before it. */
$locale = setlocale(LC_CTYPE, 'zh_CN.GBK', 'zh_CN.gbk');
$arg = escapeshellarg("a\x815");
echo bin2hex($arg), "\n";
run($locale, "printf '[%s]' " . $arg . ' ' . escapeshellarg("\nprintf INJECTED\n"));

/* The lead byte of a three byte character would take the escaping backslash. */
$locale = setlocale(LC_CTYPE, 'ja_JP.eucJP', 'ja_JP.EUC-JP');
$cmd = escapeshellcmd("a\x8fb|printf INJECTED");
echo bin2hex($cmd), "\n";
run($locale, "printf '[%s]' " . $cmd);
?>
--EXPECT--
2761813527
5b6181355d5b0a7072696e746620494e4a45435445440a5d
61625c7c7072696e746620494e4a4543544544
5b61627c7072696e74665d5b494e4a45435445445d
