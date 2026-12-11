--TEST--
GH-26177 (Phar: use-after-free of a symlink target's stream after fclose on the symlink)
--EXTENSIONS--
phar
--INI--
phar.readonly=0
phar.require_hash=0
--FILE--
<?php
function tar_entry($name, $type, $data = '', $target = '') {
    $h  = str_pad($name, 100, "\0");
    $h .= "0000644\0";
    $h .= "0000000\0";
    $h .= "0000000\0";
    $h .= sprintf("%011o\0", strlen($data));
    $h .= "00000000000\0";
    $h .= str_repeat(' ', 8);
    $h .= $type;
    $h .= str_pad($target, 100, "\0");
    $h .= "ustar\0" . "00";
    $h  = str_pad($h, 512, "\0");

    $sum = 0;
    for ($i = 0; $i < 512; $i++) {
        $sum += ord($h[$i]);
    }
    $h = substr_replace($h, sprintf("%06o\0 ", $sum), 148, 8);

    return $h . str_pad($data, (int) ceil(strlen($data) / 512) * 512, "\0");
}

$fname = __DIR__ . '/gh26177.phar.tar';
file_put_contents(
    $fname,
    tar_entry('.phar/stub.php', '0', '<?php __HALT_COMPILER(); ?>') .
    tar_entry('t', '0', 'BBBB') .
    tar_entry('link', '2', '', 't') .
    str_repeat("\0", 1024)
);

$archive = new Phar($fname);
$fw = fopen("phar://$fname/t", 'r+');
$fr = fopen("phar://$fname/link", 'r');
var_dump(fread($fr, 4));
fclose($fr);
var_dump(fwrite($fw, 'CCCC'));
fclose($fw);
var_dump(file_get_contents("phar://$fname/t"));
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/gh26177.phar.tar');
?>
--EXPECT--
string(4) "BBBB"
int(4)
string(4) "CCCC"
