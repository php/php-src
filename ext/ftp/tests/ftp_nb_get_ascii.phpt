--TEST--
ftp_nb_get() ASCII mode: CRLF folds to LF, bare CR is preserved
--EXTENSIONS--
ftp
pcntl
--FILE--
<?php
require 'server.inc';

$ftp = ftp_connect('127.0.0.1', $port);
ftp_login($ftp, 'user', 'pass');
$ftp or die("Couldn't connect to the server");

$local = __DIR__ . "/nb_get_ascii_out.txt";

$tests = [
    'crlf_boundary' => str_repeat("A", 4095) . "\n" . str_repeat("B", 10),
    'bare_cr' => "line1\nba\rre\nend" . str_repeat("X", 4078) . "\r" . str_repeat("Y", 10),
    'trailing_cr' => "trail\r",
];

foreach ($tests as $remote => $expected) {
    $ret = ftp_nb_get($ftp, $local, $remote, FTP_ASCII);
    while ($ret === FTP_MOREDATA) {
        $ret = ftp_nb_continue($ftp);
    }
    var_dump($ret === FTP_FINISHED, file_get_contents($local) === $expected);
}
?>
--CLEAN--
<?php
@unlink(__DIR__ . "/nb_get_ascii_out.txt");
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
