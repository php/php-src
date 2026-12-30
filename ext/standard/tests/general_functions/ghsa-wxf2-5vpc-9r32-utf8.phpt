--TEST--
GHSA-8w5p-3fr7-83xp (UTF-8 text is kept and means the same to the shell)
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') die('skip not for Windows');
if (!setlocale(LC_CTYPE, 'C.UTF-8', 'C.utf8', 'en_US.UTF-8', 'en_US.utf8')) die('skip UTF-8 locale not available');
?>
--FILE--
<?php
setlocale(LC_CTYPE, 'C.UTF-8', 'C.utf8', 'en_US.UTF-8', 'en_US.utf8');

$commands = [
    'grep "日本" f',
    "it's café's",
    '日本(1).txt',
    'café1|x',
    'ls 日本1 x',
    '"日本1$x"',
    "'日本|x'",
];
foreach ($commands as $input) {
    $escaped = escapeshellcmd($input);
    echo $escaped, "\n  ", shell_exec("printf '[%s]' " . $escaped), "\n";
}

$arguments = ['日本', '日本1', "日本1'x", '日本12'];
foreach ($arguments as $input) {
    $escaped = escapeshellarg($input);
    echo $escaped, "\n  ", shell_exec("printf '[%s]' " . $escaped), "\n";
}
?>
--EXPECT--
grep "日本" f
  [grep][日本][f]
it's café's
  [its cafés]
日本''\(1\).txt
  [日本(1).txt]
café''1\|x
  [café1|x]
ls 日本''1 x
  [ls][日本1][x]
"日本""1\$x"
  [日本1$x]
'日本''\|x'
  [日本\|x]
'日本'
  [日本]
'日本''1'
  [日本1]
'日本''1'\''x'
  [日本1'x]
'日本12'
  [日本12]
