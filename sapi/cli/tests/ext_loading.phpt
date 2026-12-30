--TEST--
Extension loading
--SKIPIF--
<?php
require dirname(__DIR__, 3) . '/ext/dl_test/tests/skip.inc';
?>
--FILE--
<?php

function loadZendExt($extension) {
    $cmd = [
        PHP_BINARY, '-n',
        '-dextension_dir=' . ini_get('extension_dir'),
        '-dzend_extension=' . $extension,
        '-r', 'echo "Done.";'
    ];
    $proc = proc_open($cmd, [['null'], ['pipe', 'w'], ['redirect', 1]], $pipes);
    echo "#####OUTPUT_BEGIN####\n", stream_get_contents($pipes[1]), "\n######OUTPUT_END#####\n";
}

echo "Only extension name:\n";
loadZendExt('dl_test');

echo "Name with file extension:\n";
$name = PHP_OS_FAMILY == 'Windows' ? 'php_dl_test.dll' : 'dl_test.so';
loadZendExt($name);

echo "Absolute path:\n";
$path = ini_get('extension_dir') . DIRECTORY_SEPARATOR . $name;
loadZendExt($path);

echo "Unknown extension name (unknown):\n";
loadZendExt('unknown_ext');

echo "Name with file extension (unknown):\n";
$name = PHP_OS_FAMILY == 'Windows' ? 'php_unknown_ext.dll' : 'unknown_ext.so';
loadZendExt($name);

echo "Absolute path (unknown):\n";
$path = ini_get('extension_dir') . DIRECTORY_SEPARATOR . $name;
loadZendExt($path);

?>
--EXPECTF--
Only extension name:
#####OUTPUT_BEGIN####
Done.
######OUTPUT_END#####
Name with file extension:
#####OUTPUT_BEGIN####
Done.
######OUTPUT_END#####
Absolute path:
#####OUTPUT_BEGIN####
Done.
######OUTPUT_END#####
Unknown extension name (unknown):
#####OUTPUT_BEGIN####

Warning: Failed loading Zend extension 'unknown_ext' (tried: %s) in Unknown on line 0
Done.
######OUTPUT_END#####
Name with file extension (unknown):
#####OUTPUT_BEGIN####

Warning: Failed loading Zend extension '%Sunknown_ext%S' (tried: %s) in Unknown on line 0
Done.
######OUTPUT_END#####
Absolute path (unknown):
#####OUTPUT_BEGIN####
Failed loading %s
Done.
######OUTPUT_END#####
