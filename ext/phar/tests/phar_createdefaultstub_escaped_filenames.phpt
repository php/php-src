--TEST--
Phar::createDefaultStub() quotes filenames and calculates the stub offset
--EXTENSIONS--
phar
--FILE--
<?php
$index = "entry'\\name.php";
$web = "web';\$GLOBALS['phar_stub_injected']=true;//";
$quoted = static fn (string $name): string => "'" . str_replace(['\\', "'"], ['\\\\', "\\'"], $name) . "'";
$stub = Phar::createDefaultStub($index, $web);

var_dump(str_contains($stub, '$web = ' . $quoted($web) . ';'));
var_dump(str_contains($stub, 'const START = ' . $quoted($index) . ';'));
preg_match('/const LEN = (\\d+);/', $stub, $match);
var_dump((int) $match[1] === strlen($stub) + 2);

$longStub = Phar::createDefaultStub(str_repeat("'", 400), str_repeat('\\', 400));
preg_match('/const LEN = (\\d+);/', $longStub, $match);
var_dump((int) $match[1] === strlen($longStub) + 2);

$control = "line\nquote'\"tab\t.php";
$controlStub = Phar::createDefaultStub($control);
var_dump(str_contains($controlStub, 'const START = ' . $quoted($control) . ';'));

try {
    Phar::createDefaultStub("index\0.php");
    echo "NUL accepted\n";
} catch (ValueError|PharException $e) {
    echo "NUL rejected\n";
}
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
NUL rejected
