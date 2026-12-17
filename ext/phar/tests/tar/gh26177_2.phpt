--TEST--
GH-26177 (Phar: stream shared with a symlink handle must survive flushing and closing in any order)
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

$fname = __DIR__ . '/gh26177_2.phar.tar';
file_put_contents(
    $fname,
    tar_entry('.phar/stub.php', '0', '<?php __HALT_COMPILER(); ?>') .
    tar_entry('t', '0', 'AAAA') .
    tar_entry('link', '2', '', 't') .
    tar_entry('link2', '2', '', 'link') .
    str_repeat("\0", 1024)
);

$archive = new Phar($fname);

echo "Flush, then close the symlink first\n";
$fw = fopen("phar://$fname/t", 'r+');
$fr = fopen("phar://$fname/link", 'r');
fwrite($fw, 'BBBB');
fflush($fw);
fclose($fr);
rewind($fw);
var_dump(fread($fw, 4));
fclose($fw);

echo "Close the target first\n";
$fw = fopen("phar://$fname/t", 'r+');
$fr = fopen("phar://$fname/link", 'r');
$fr2 = fopen("phar://$fname/link", 'r');
fwrite($fw, 'CCCC');
fclose($fw);
var_dump(fread($fr, 4));
fclose($fr);
var_dump(fread($fr2, 4));
fclose($fr2);

echo "Flush the archive while only the symlink is open\n";
$archive->startBuffering();
$fw = fopen("phar://$fname/t", 'r+');
$fr = fopen("phar://$fname/link", 'r');
fwrite($fw, 'DDDD');
fclose($fw);
$archive->stopBuffering();
var_dump(fread($fr, 4));
fclose($fr);

echo "Replace a symlink in the middle of a chain\n";
$fw = fopen("phar://$fname/t", 'r+');
$fr = fopen("phar://$fname/link2", 'r');
$fl = fopen("phar://$fname/link", 'r+');
fclose($fr);
var_dump(fwrite($fw, 'EEEE'));
fclose($fw);
fclose($fl);
var_dump(file_get_contents("phar://$fname/t"));

echo "Delete the target\n";
unset($archive['link2'], $archive['link']);
$archive = null;
Phar::unlinkArchive($fname);
file_put_contents(
    $fname,
    tar_entry('.phar/stub.php', '0', '<?php __HALT_COMPILER(); ?>') .
    tar_entry('t', '0', 'AAAA') .
    tar_entry('link', '2', '', 't') .
    str_repeat("\0", 1024)
);
$archive = new Phar($fname);
$archive->startBuffering();
$fw = fopen("phar://$fname/t", 'r+');
$fr = fopen("phar://$fname/link", 'r');
fclose($fw);
unset($archive['t']);
fclose($fr);
$archive->stopBuffering();
var_dump(isset($archive['t']));
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/gh26177_2.phar.tar');
?>
--EXPECT--
Flush, then close the symlink first
string(4) "BBBB"
Close the target first
string(4) "CCCC"
string(4) "CCCC"
Flush the archive while only the symlink is open
string(4) "DDDD"
Replace a symlink in the middle of a chain
int(4)
string(4) "EEEE"
Delete the target
bool(false)
