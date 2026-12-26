<?php
$dir = ini_get('upload_tmp_dir');
$temp = fopen('php://temp/maxmemory:0', 'w+');
fwrite($temp, 'x');
file_put_contents('php://stderr', count(glob($dir . '/*')) . " files before the hard timeout\n");
hash_pbkdf2('md5', '', '', PHP_INT_MAX);
