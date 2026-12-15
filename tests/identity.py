"""Validate the generated dashboard identity using disposable files only."""
import base64
from pathlib import Path
import re
import sys
import tempfile

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import management


def check(path):
    management.header = path
    management.generate()
    data = path.read_text('ascii')
    password, auth = re.findall(r'dash(?:Password|Auth)\[\]="([^"]+)"', data)
    assert len(password) >= 24
    assert auth == 'Basic ' + base64.b64encode(('admin:' + password).encode()).decode()
    crt, key = re.findall(r'R"TLS\((.*?)\)TLS"', data, re.S)
    cert = x509.load_pem_x509_certificate(crt.encode())
    private = serialization.load_pem_private_key(key.encode(), password=None)
    assert private.public_key().public_numbers() == cert.public_key().public_numbers()
    names = cert.extensions.get_extension_for_class(x509.SubjectAlternativeName).value
    assert {str(ip) for ip in names.get_values_for_type(x509.IPAddress)} == {'192.168.4.1', '192.168.5.1'}
    digest = bytes(map(int, re.search(r'dashPin\[\]=\{([^}]+)\}', data)[1].split(',')))
    assert digest == cert.fingerprint(hashes.SHA256())
    try:
        management.generate()
    except FileExistsError:
        assert path.read_text('ascii') == data
    else:
        raise AssertionError('A second run would replace the pairing identity')
    return password, digest


with tempfile.TemporaryDirectory() as folder:
    a = check(Path(folder) / 'a.h')
    b = check(Path(folder) / 'b.h')
    assert all(x != y for x, y in zip(a, b))
