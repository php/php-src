--TEST--
implode() with packed strings and elements requiring conversion
--FILE--
<?php
$parts = ["", "a\0b", "", "я", ""];
foreach (["", "\0", "::"] as $separator) {
    echo bin2hex(implode($separator, $parts)), "\n";
}
echo strlen(implode(array_fill(0, 10000, 'ab'))), "\n";
var_dump(implode('', ['', '']));

unset($parts[1]);
echo implode('/', $parts), "\n";
echo implode('/', ['x' => 'one', 'y' => 'two']), "\n";

$value = 'two';
$pieces = ['one', &$value, 'three'];
$value = 'TWO';
echo implode('/', $pieces), "\n";
echo implode('/', ['one', 'two', 3]), "\n";

$pieces = ['one', new class {
    public function __toString(): string {
        global $pieces;
        $pieces = [];
        return 'two';
    }
}, 'three'];
echo implode('/', $pieces), "\n";
var_dump($pieces);
?>
--EXPECT--
610062d18f
006100620000d18f00
3a3a6100623a3a3a3ad18f3a3a
20000
string(0) ""
//я/
one/two
one/TWO/three
one/two/3
one/two/three
array(0) {
}
