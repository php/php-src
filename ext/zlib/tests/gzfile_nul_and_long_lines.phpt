--TEST--
gzfile(): NUL bytes must be preserved and long lines must not be split
--EXTENSIONS--
zlib
--FILE--
<?php
$filename = __DIR__ . '/gzfile_nul_and_long_lines.gz';

file_put_contents($filename, gzencode("before\0after\nline2\n"));
$lines = gzfile($filename);
var_dump(array_map('addslashes', $lines));

$handle = gzopen($filename, 'rb');
$gzgetsLines = [];
while (($line = gzgets($handle)) !== false) {
    $gzgetsLines[] = $line;
}
gzclose($handle);
var_dump($lines === $gzgetsLines);

file_put_contents($filename, gzencode(str_repeat('x', 20000) . "\n"));
$lines = gzfile($filename);
var_dump(count($lines));
var_dump(strlen($lines[0]));
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/gzfile_nul_and_long_lines.gz');
?>
--EXPECT--
array(2) {
  [0]=>
  string(14) "before\0after
"
  [1]=>
  string(6) "line2
"
}
bool(true)
int(1)
int(20001)
