#!/bin/sh
# Timings for the cases that have been slow. Run from the project folder.
for f in bench/*.ari; do
  ./aris build "$f" -o /tmp/aris_bench || exit 1
  python3 -c "import subprocess,time,sys;t=time.time();subprocess.run(['/tmp/aris_bench'],stdout=subprocess.DEVNULL,check=True);print('%-22s %.3f s'%(sys.argv[1],time.time()-t))" "$f"
done
