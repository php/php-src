--TEST--
GHSA-8w5p-3fr7-83xp (Windows splits characters exactly as the command decoder does)
--SKIPIF--
<?php
if (PHP_OS_FAMILY !== 'Windows') die('skip only for Windows');
?>
--FILE--
<?php
function show(array $inputs): void
{
    foreach ($inputs as $input) {
        echo bin2hex($input), ': cmd=', bin2hex(escapeshellcmd($input)),
            ' arg=', bin2hex(escapeshellarg($input)), "\n";
    }
}

/* The C runtime locale does not decide how CreateProcessW() sees the command. */
setlocale(LC_CTYPE, '.936', 'Chinese_China.936');

echo "UTF-8 decoder: ", sapi_windows_cp_get(), "\n";
/* Valid UTF-8 is kept, even next to shell syntax. */
show([
    "Andr\xc3\xa9\\doc.txt",
    "\xe6\x96\x87(1).txt",
    "\xc3\xa4|b",
    "\xe6\x96\x87\\",
]);

ini_set('default_charset', 'GBK');
echo "GBK decoder: ", sapi_windows_cp_get(), "\n";
show([
    /* Complete characters whose trail byte is shell syntax in ASCII. */
    "a\x81|b",
    "a\x81^b",
    "a\x95\x5c",
    /* A lead byte without a valid trail byte cannot hide or swallow syntax. */
    "a\x81",
    "a\x81 |b",
    /* Real backslashes before the closing quote are still doubled. */
    "a\x95\x5c\\",
]);

/* Each escaped argument must reach the child as exactly one argument. */
$child = __DIR__ . '/ghsa-wxf2-5vpc-9r32-win32.child.php';
file_put_contents($child, '<?php echo count($argv) - 1, " ", end($argv);');
$php = '"' . getenv('TEST_PHP_EXECUTABLE') . '" -n "' . $child . '" ';
foreach (["a\x81", "a\x95\x5c", "a\x95\x5c\\"] as $input) {
    echo bin2hex($input), ': ', shell_exec($php . escapeshellarg($input) . ' END'), "\n";
}
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/ghsa-wxf2-5vpc-9r32-win32.child.php');
?>
--EXPECT--
UTF-8 decoder: 65001
416e6472c3a95c646f632e747874: cmd=416e6472c3a95e5c646f632e747874 arg=22416e6472c3a95c646f632e74787422
e696872831292e747874: cmd=e696875e28315e292e747874 arg=22e696872831292e74787422
c3a47c62: cmd=c3a45e7c62 arg=22c3a47c6222
e696875c: cmd=e696875e5c arg=22e696875c5c22
GBK decoder: 936
61817c62: cmd=61817c62 arg=2261817c6222
61815e62: cmd=61815e62 arg=2261815e6222
61955c: cmd=61955c arg=2261955c22
6181: cmd=61 arg=226122
6181207c62: cmd=61205e7c62 arg=2261207c6222
61955c5c: cmd=61955c5e5c arg=2261955c5c5c22
6181: 2 END
61955c: 2 END
61955c5c: 2 END
