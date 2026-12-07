--TEST--
GH-26129: move_uploaded_file() sets 0666 minus the current umask
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') die('skip not for Windows');
?>
--INI--
upload_tmp_dir={PWD}
--POST_RAW--
Content-type: multipart/form-data, boundary=AaB03x

--AaB03x
content-disposition: form-data; name="file1"; filename="file1.txt"
Content-Type: text/plain

abcdef
--AaB03x--
--FILE--
<?php
$destination = __DIR__ . '/gh26129.tmp';

umask(027);
var_dump(move_uploaded_file($_FILES['file1']['tmp_name'], $destination));
clearstatcache();
printf("%o\n", fileperms($destination) & 0777);
printf("%o\n", umask());
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/gh26129.tmp');
?>
--EXPECT--
bool(true)
640
27
