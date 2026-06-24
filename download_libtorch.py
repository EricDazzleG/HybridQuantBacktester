import os
import urllib.request
import zipfile
import sys

URL = "https://download.pytorch.org/libtorch/cpu/libtorch-win-shared-with-deps-2.1.0%2Bcpu.zip"
DEST_DIR = "third_party"
ZIP_NAME = "libtorch.zip"
TARGET_PATH = os.path.join(DEST_DIR, ZIP_NAME)

def download_and_extract():
    if not os.path.exists(DEST_DIR):
        os.makedirs(DEST_DIR)
        
    libtorch_path = os.path.join(DEST_DIR, "libtorch")
    if os.path.exists(libtorch_path):
        print(f"LibTorch already exists in {libtorch_path}. Skipping download.")
        return

    print(f"Downloading LibTorch from {URL}...")
    
    def report_progress(block_num, block_size, total_size):
        read_so_far = block_num * block_size
        if total_size > 0:
            percent = min(100, (read_so_far * 100) // total_size)
            sys.stdout.write(f"\rDownloading... {percent}% ({read_so_far // (1024*1024)}MB / {total_size // (1024*1024)}MB)")
            sys.stdout.flush()
        else:
            sys.stdout.write(f"\rDownloading... {read_so_far // (1024*1024)}MB")
            sys.stdout.flush()

    try:
        req = urllib.request.Request(URL, headers={'User-Agent': 'Mozilla/5.0'})
        with urllib.request.urlopen(req) as response, open(TARGET_PATH, 'wb') as out_file:
            total_size = int(response.info().get('Content-Length', 0))
            block_size = 1024 * 1024
            block_num = 0
            while True:
                buffer = response.read(block_size)
                if not buffer:
                    break
                out_file.write(buffer)
                block_num += 1
                report_progress(block_num, block_size, total_size)
        print("\nDownload complete. Extracting...")
        
        with zipfile.ZipFile(TARGET_PATH, 'r') as zip_ref:
            zip_ref.extractall(DEST_DIR)
            
        print("Extraction complete.")
        
        # Clean up zip file
        if os.path.exists(TARGET_PATH):
            os.remove(TARGET_PATH)
            
    except Exception as e:
        print(f"\nError: {e}")
        if os.path.exists(TARGET_PATH):
            os.remove(TARGET_PATH)
        sys.exit(1)

if __name__ == "__main__":
    download_and_extract()
