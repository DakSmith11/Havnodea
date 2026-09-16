import cv2

print("Hello, World!")

img = cv2.imread(r"C:\Users\Dakot\Downloads\ren fair pic.jpg")

# Check if the image was successfully loaded
if img is None:
    print("Error: Could not open or find the image.")
else:
    # 2. Display the image in a window named 'Display Window'
    cv2.imshow('Display Window', img)

    # 3. Wait indefinitely for a key press (0 means wait forever)
    cv2.waitKey(0)

    # 4. Close all open GUI windows cleanly
    cv2.destroyAllWindows()