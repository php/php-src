--TEST--
GH-26258 (Windows NTS treats UNC paths as relative when checking path length)
--SKIPIF--
<?php
if (PHP_OS_FAMILY !== 'Windows') die('skip Windows only');
if (PHP_ZTS) die('skip NTS only');
if (__DIR__[1] !== ':' || !is_writable('\\\\localhost\\' . str_replace(':', '$', __DIR__))) {
    die('skip Requires a writable local administrative share');
}
?>
--FILE--
<?php
$unc = '\\\\localhost\\' . str_replace(':', '$', __DIR__) . '\\';
// Including the CWD would reach MAX_PATH for files and MAX_PATH - 12 for mkdir().
$length = strlen(getcwd()) + 1 + strlen($unc);
$file = str_pad('gh26258_file', 260 - $length, '_');
$dir = str_pad('gh26258_dir', 248 - $length, '_');

touch(__DIR__ . '\\' . $file);
var_dump(file_exists($unc . $file));
unlink(__DIR__ . '\\' . $file);

var_dump(mkdir($unc . $dir));
rmdir(__DIR__ . '\\' . $dir);
?>
--EXPECT--
bool(true)
bool(true)
