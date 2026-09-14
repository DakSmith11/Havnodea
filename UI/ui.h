#ifndef UI_H
#define UI_H

void uiHello();

#endif
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Music Reader Interface</title>
  <link rel="stylesheet" href="https://cdnjs.cloudflare.com/ajax/libs/font-awesome/6.4.0/css/all.min.css">
  <style>
    * {
      box-sizing: border-box;
      margin: 0;
      padding: 0;
    }

    body {
      font-family: Arial, sans-serif;
      background-color: #f4f4f4;
      display: flex;
      justify-content: center;
      align-items: center;
      min-height: 100vh;
    }

    /* Main Container Frame */
    .app-frame {
      width: 900px;
      background: #fff;
      border: 8px solid #000;
      border-radius: 36px;
      padding: 20px 25px;
      box-shadow: 0 10px 25px rgba(0,0,0,0.15);
      position: relative;
    }

    /* Top Navigation Bar */
    .top-bar {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 15px;
      margin-bottom: 20px;
    }

    .icon-group {
      display: flex;
      align-items: center;
      gap: 15px;
    }

    .icon-btn {
      background: none;
      border: none;
      font-size: 1.8rem;
      color: #3b82f6;
      cursor: pointer;
    }

    .search-box {
      flex: 1;
      display: flex;
      align-items: center;
      border: 2px solid #333;
      border-radius: 25px;
      padding: 8px 16px;
      background: #fff;
    }

    .search-box input {
      border: none;
      outline: none;
      width: 100%;
      font-size: 1.2rem;
      color: #777;
      margin: 0 10px;
    }

    /* Main Content Area */
    .content-grid {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 25px;
      align-items: start;
    }

    /* Left - Music Sheet Viewer */
    .sheet-container {
      background: #eee;
      padding: 15px;
      border-radius: 8px;
      display: flex;
      justify-content: center;
    }

    .sheet-container img {
      width: 100%;
      height: auto;
      background: #fff;
      box-shadow: 0 4px 8px rgba(0,0,0,0.1);
    }

    /* Right - Control Panels */
    .controls-panel {
      display: flex;
      flex-direction: column;
      gap: 20px;
    }

    .top-controls {
      display: grid;
      grid-template-columns: 2.2fr 1fr 0.9fr 1fr;
      gap: 12px;
      align-items: center;
    }

    /* Soft Orange Card Buttons */
    .card-btn {
      background-color: #fcd5bd;
      border: none;
      border-radius: 16px;
      padding: 15px 10px;
      height: 100%;
      font-size: 1.3rem;
      font-weight: bold;
      color: #4a382e;
      cursor: pointer;
      display: flex;
      flex-direction: column;
      justify-content: center;
      align-items: center;
      transition: background 0.2s;
    }

    .card-btn:hover, .vocal-btn:hover {
      background-color: #f7bda0;
    }

    .vocal-grid {
      display: grid;
      grid-template-rows: 1fr 1fr;
      gap: 10px;
    }

    .vocal-btn {
      background-color: #fcd5bd;
      border: none;
      border-radius: 12px;
      font-size: 1.4rem;
      color: #4a382e;
      font-weight: bold;
      cursor: pointer;
      display: flex;
      justify-content: center;
      align-items: center;
      padding: 14px 18px;
    }

    /* Single middle Piano button vertically centered */
    .piano-btn-container {
      display: flex;
      align-items: center;
      justify-content: center;
      height: 100%;
    }

    /* Action Buttons Row */
    .action-row {
      display: grid;
      grid-template-columns: 1fr 1fr 1.5fr;
      gap: 15px;
      align-items: center;
    }

    .action-btn {
      background-color: #fcd5bd;
      border: none;
      border-radius: 16px;
      height: 90px;
      font-size: 2rem;
      color: #000;
      cursor: pointer;
      display: flex;
      justify-content: center;
      align-items: center;
    }

    .submit-btn {
      background-color: #38bdf8;
      border: none;
      border-radius: 16px;
      height: 90px;
      font-size: 1.4rem;
      font-weight: bold;
      color: #000;
      cursor: pointer;
    }

    /* Bottom Floating Nav */
    .bottom-nav {
      display: flex;
      justify-content: flex-end;
      align-items: center;
      gap: 20px;
      margin-top: 10px;
    }

    .home-icon {
      font-size: 2.5rem;
      color: #333;
      cursor: pointer;
    }

    .add-btn {
      width: 55px;
      height: 55px;
      background-color: #0284c7;
      border-radius: 50%;
      border: none;
      color: #fff;
      font-size: 2rem;
      cursor: pointer;
      display: flex;
      justify-content: center;
      align-items: center;
    }
  </style>
</head>
<body>

  <div class="app-frame">
    <!-- Top Navigation -->
    <div class="top-bar">
      <div class="icon-group">
        <button class="icon-btn"><i class="fas fa-question-circle"></i></button>
        <button class="icon-btn"><i class="far fa-envelope"></i></button>
        <button class="icon-btn"><i class="fas fa-cog"></i></button>
      </div>
      <div class="search-box">
        <i class="fas fa-search"></i>
        <input type="text" placeholder="search library">
        <i class="fas fa-times"></i>
      </div>
      <button class="icon-btn"><i class="fas fa-book-medical"></i></button>
    </div>

    <!-- Main Content -->
    <div class="content-grid">
      <!-- Left: Sheet Music Display -->
      <div class="sheet-container">
        <img src="https://via.placeholder.com/300x420?text=Sheet+Music+Viewer" alt="Sheet Music">
      </div>

      <!-- Right: Control Panel -->
      <div class="controls-panel">
        
        <!-- Measure & Parts Selection (S, A, P, T, B) -->
        <div class="top-controls">
          <button class="card-btn">
            <i class="fas fa-music" style="margin-bottom: 8px;"></i>
            Measure #
          </button>
          
          <div class="vocal-grid">
            <button class="vocal-btn">S</button>
            <button class="vocal-btn">A</button>
          </div>

          <div class="piano-btn-container">
            <button class="vocal-btn" style="width: 100%;">P</button>
          </div>
          
          <div class="vocal-grid">
            <button class="vocal-btn">T</button>
            <button class="vocal-btn">B</button>
          </div>
        </div>

        <!-- Action Controls -->
        <div class="action-row">
          <button class="action-btn"><i class="fas fa-play-circle"></i></button>
          <button class="action-btn"><i class="fas fa-redo"></i></button>
          <button class="submit-btn">Submit</button>
        </div>

        <!-- Bottom Floating Nav -->
        <div class="bottom-nav">
          <i class="fas fa-home home-icon"></i>
          <button class="add-btn"><i class="fas fa-plus"></i></button>
        </div>

      </div>
    </div>
  </div>

</body>
</html>