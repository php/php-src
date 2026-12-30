--TEST--
GH-25959 ("consumed" stream filter loses or repeats data)
--FILE--
<?php
var_dump(file_get_contents('php://filter/read=consumed/resource=data:,ab'));
var_dump(file_get_contents('php://filter/read=consumed|consumed/resource=data:,ab'));

$name = __DIR__ . '/gh25959.tmp';
file_put_contents($name, "l1\nl2\nl3\n");

$f = fopen($name, 'r');
stream_filter_append($f, 'consumed');
var_dump(stream_get_contents($f));
fclose($f);

$f = fopen($name, 'r');
stream_filter_append($f, 'consumed');
while (($line = fgets($f)) !== false) {
    var_dump($line);
}
fclose($f);

$f = fopen($name, 'r');
$filter = stream_filter_append($f, 'consumed');
var_dump(fread($f, 3));
stream_filter_remove($filter);
var_dump(stream_get_contents($f));
fclose($f);
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/gh25959.tmp');
?>
--EXPECT--
string(2) "ab"
string(2) "ab"
string(9) "l1
l2
l3
"
string(3) "l1
"
string(3) "l2
"
string(3) "l3
"
string(3) "l1
"
string(6) "l2
l3
"
