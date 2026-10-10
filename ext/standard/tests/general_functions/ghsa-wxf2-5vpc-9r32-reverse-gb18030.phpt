--TEST--
GHSA-8w5p-3fr7-83xp (digit after UTF-8 cannot start a GB18030 character that takes shell syntax)
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') die('skip not for Windows');
if (!setlocale(LC_CTYPE, 'C.UTF-8', 'C.utf8')) die('skip C.UTF-8 locale not available');
if (!setlocale(LC_CTYPE, 'zh_CN.GB18030', 'zh_CN.gb18030')) die('skip zh_CN.GB18030 locale not available');
if (!is_executable('/bin/bash')) die('skip /bin/bash not available');
?>
--FILE--
<?php
$locale = setlocale(LC_CTYPE, 'zh_CN.GB18030', 'zh_CN.gb18030');
setlocale(LC_CTYPE, 'C.UTF-8', 'C.utf8');

/* bash decodes the command in the locale set by LC_ALL */
function run(string $cmd, string $locale): string
{
    $proc = proc_open(['/bin/bash', '-c', $cmd], [1 => ['pipe', 'w']], $pipes, null, ['LC_ALL' => $locale]);
    $out = stream_get_contents($pipes[1]);
    fclose($pipes[1]);
    proc_close($proc);
    return $out;
}

/* The backslash would be the third byte of a four byte character */
$escaped = escapeshellcmd("a\u{4E01}0&printf INJECTED");
echo $escaped, "\n", run("printf '[%s]' " . $escaped, $locale), "\n";

/* The closing quote would be the third byte of a four byte character */
$escaped = escapeshellarg("a\u{672C}1") . ' ' . escapeshellarg(';printf INJECTED;');
echo $escaped, "\n", run("printf '[%s]' " . $escaped, $locale), "\n";

/* The space would be the third byte of a four byte character */
$escaped = escapeshellcmd("\u{529F}9 *");
echo $escaped, "\n", run("printf '[%s]' " . $escaped, $locale), "\n";

/* The opening quote would be the third byte of a four byte character */
$escaped = escapeshellcmd("\u{672C}0'x' y");
echo $escaped, "\n", run("printf '[%s]' " . $escaped, $locale), "\n";
?>
--EXPECT--
a丁''0\&printf INJECTED
[a丁0&printf][INJECTED]
'a本''1' ';printf INJECTED;'
[a本1][;printf INJECTED;]
功''9 \*
[功9][*]
本''0'x' y
[本0x][y]
