--TEST--
GHSA-8w5p-3fr7-83xp (neutralize multibyte shell syntax before a locale-aware shell)
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') die('skip not for Windows');
if (setlocale(LC_ALL, 'invalid') === 'invalid') die('skip setlocale() is broken /w musl');
if (!setlocale(LC_CTYPE, 'zh_CN.GBK', 'zh_CN.gbk')) die('skip zh_CN.GBK locale not available');
if (!is_executable('/bin/bash')) die('skip /bin/bash not available');
/* BSD libc accepts any GBK trail byte, so a GBK shell swallows the escape and fails closed */
if (escapeshellcmd("\x81\x7f") === "\x81\x7f") die('skip libc does not validate GBK trail bytes');
?>
--FILE--
<?php
require __DIR__ . '/ghsa-wxf2-5vpc-9r32.inc';

$locale = setlocale(LC_CTYPE, 'zh_CN.GBK', 'zh_CN.gbk');
/* bash decodes the command in the locale set by LC_ALL */
ghsa_wxf2_run(function (string $cmd) use ($locale): string {
    $proc = proc_open(['/bin/bash', '-c', $cmd], [1 => ['pipe', 'w']], $pipes, null, ['LC_ALL' => $locale]);
    $out = stream_get_contents($pipes[1]);
    fclose($pipes[1]);
    proc_close($proc);
    return $out;
});
?>
--EXPECT--
61817c7072696e746620494e4a4543544544 -> 618127275c7c7072696e746620494e4a4543544544
  args: [61817c7072696e7466][494e4a4543544544]
6181607072696e746620494e4a454354454460 -> 618127275c607072696e746620494e4a45435445445c60
  args: [6181607072696e7466][494e4a454354454460]
61955c3b7072696e746620494e4a4543544544 -> 619527275c5c5c3b7072696e746620494e4a4543544544
  args: [61955c3b7072696e7466][494e4a4543544544]
61955cb57c -> 619527275c5cb527275c7c
  args: [61955cb57c]
2761817c7072696e746620494e4a454354454427 -> 276181275c7c277072696e746620494e4a454354454427
  args: [61817c7072696e746620494e4a4543544544]
226181607072696e746620494e4a454354454460955c22 -> 226181225c60227072696e746620494e4a45435445445c6095225c5c2222
  args: [6181607072696e746620494e4a454354454460955c]
