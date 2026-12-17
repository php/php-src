<?php
$dir = ini_get('upload_tmp_dir');
move_uploaded_file($_FILES['moved']['tmp_name'], $dir . '/moved');
$temp = fopen('php://temp/maxmemory:0', 'w+');
fwrite($temp, 'x');
file_put_contents('php://stderr', count(glob($dir . '/*')) . " files before the hard memory limit\n");
random_bytes(64 * 1024 * 1024);
