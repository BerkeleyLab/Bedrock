# Sets up LiteX as needed by bedrock, specifically projects/trigger_capture
# It's a monster!
# Definitely needs network access
# Expect to start this in a blank directory, where you have write access
# Probably should use a python venv instead of --break-system-packages
# Total disk space consumed: about 810 MB
# How to use litex_setup_freeze_repos()?
set -ex

rm -f litex_setup.py
# See https://github.com/enjoy-digital/litex
wget https://raw.githubusercontent.com/enjoy-digital/litex/cb7527b6a2e731e6e126d34756ba2c1d9fb86f0a/litex_setup.py
echo "4ea71b4b48e2312a5b326c71081f5071616aee5be660df12b510eaf70d33ffc8 litex_setup.py" | sha256sum -c
# patch one line to disable auto-update
patch litex_setup.py << EOT
1183c1183
<     if not args.dev:
---
>     if False and not args.dev:
EOT

# Now that we're quite sure we have the litex_setup we want,
# go ahead and run it.
python3 litex_setup.py --init --update --tag 2026.04 --config standard
cd pythondata-software-picolibc && git checkout 2026.04 && git submodule update --init --recursive && cd ..
python3 litex_setup.py install --break-system-packages
git clone https://github.com/litex-hub/pythondata-cpu-picorv32.git
cd pythondata-cpu-picorv32 && git checkout 2026.04 && PYTHONPATH=. pip3 install --no-build-isolation --break-system-packages -e . && cd ..

echo "DONE"
