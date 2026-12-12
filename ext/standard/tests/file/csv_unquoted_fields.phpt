--TEST--
CSV parsing of unquoted records and transitions to quoted fields
--FILE--
<?php
setlocale(LC_CTYPE, 'C');
$lines = [
    ",a,,b,\r\n",
    "  a , b\t,\r",
    "Иван,東京,42\n",
    "a\0b,c",
    "a\r,b\n",
    "a,  \"b,c\",d\n",
    "\n",
];
foreach ($lines as $line) {
    echo json_encode(str_getcsv($line, escape: ''), JSON_UNESCAPED_UNICODE), "\n";
}
$file = fopen('php://memory', 'w+');
fwrite($file, "one,two,\r\nthree,\"four\nfive\"\nsix,seven");
rewind($file);
for ($i = 0; $i < 3; $i++) {
    echo json_encode(fgetcsv($file, escape: '')), "\n";
}
?>
--EXPECT--
["","a","","b",""]
["  a "," b\t",""]
["Иван","東京","42"]
["a\u0000b","c"]
["a","b"]
["a","b,c","d"]
[null]
["one","two",""]
["three","four\nfive"]
["six","seven"]
