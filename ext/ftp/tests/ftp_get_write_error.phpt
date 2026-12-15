--TEST--
Downloads fail when writing to the output stream fails
--EXTENSIONS--
ftp
pcntl
--FILE--
<?php
require 'server.inc';

class FailingWrite {
    public $context;
    public static $failOn;
    public function stream_open($path, $mode, $options, &$opened_path) {
        return true;
    }
    public function stream_write($data) {
        return str_starts_with($data, self::$failOn) ? false : strlen($data);
    }
}

stream_wrapper_register('failing', FailingWrite::class);

$ftp = ftp_connect('127.0.0.1', $port);
ftp_login($ftp, 'user', 'pass');
$ftp or die("Couldn't connect to the server");

// An unread transfer reply would be returned here instead of the reply to PWD.
// ftp_pwd() is not used because it caches its result.
function dump_pwd_reply_code($ftp) {
    var_dump(substr(ftp_raw($ftp, 'PWD')[0], 0, 3));
}

// The file is "trail\r": fail the write of the text, then the write of the final CR.
// The final CR is only written separately in ASCII mode.
foreach ([["t", FTP_ASCII], ["\r", FTP_ASCII], ["t", FTP_BINARY]] as [$failOn, $mode]) {
    FailingWrite::$failOn = $failOn;

    // ftp_nb_fget() does not keep the stream alive, so it has to stay in a variable.
    $out = fopen('failing://out', 'w');

    var_dump(ftp_fget($ftp, $out, 'trailing_cr', $mode));
    dump_pwd_reply_code($ftp);

    $ret = ftp_nb_fget($ftp, $out, 'trailing_cr', $mode);
    while ($ret === FTP_MOREDATA) {
        $ret = ftp_nb_continue($ftp);
    }
    var_dump($ret === FTP_FAILED);
    dump_pwd_reply_code($ftp);
}
?>
--EXPECTF--
Warning: ftp_fget(): Failed to write to the output stream in %s on line %d
bool(false)
string(3) "257"

Warning: ftp_nb_%s(): Failed to write to the output stream in %s on line %d
bool(true)
string(3) "257"

Warning: ftp_fget(): Failed to write to the output stream in %s on line %d
bool(false)
string(3) "257"

Warning: ftp_nb_%s(): Failed to write to the output stream in %s on line %d
bool(true)
string(3) "257"

Warning: ftp_fget(): Failed to write to the output stream in %s on line %d
bool(false)
string(3) "257"

Warning: ftp_nb_%s(): Failed to write to the output stream in %s on line %d
bool(true)
string(3) "257"
