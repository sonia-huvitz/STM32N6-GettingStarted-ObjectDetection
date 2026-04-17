# __Object Detection Getting Started__

---

STM32N6 마이크로컨트롤러에서 [STEdgeAI](https://www.st.com/en/development-tools/stedgeai-core.html) 생성 모델을 실행하는 실시간 임베디드 환경을 제공하는 프로젝트로, 객체 감지 애플리케이션을 타겟으로 합니다. 코드는 성능보다 명확성과 이해도를 우선시하여 추가 개발의 이상적인 출발점이 됩니다.

![Image sample](_htmresc/sample.PNG)
감지된 클래스와 신뢰도 수준이 바운딩 박스에 표시됩니다.

이 프로젝트는 하드웨어에 직접 배포할 수 있는 독립형 프로젝트입니다. 또한 [ST ModelZoo 저장소](https://github.com/STMicroelectronics/stm32ai-modelzoo-services)와 통합되어 있으며, 객체 감지 유스케이스 배포에 필요합니다. ModelZoo를 사용하면 지원되는 모든 모델을 학습, 평가 및 자동 배포할 수 있습니다. ModelZoo의 일부로 이 프로젝트를 사용하려면 [stm32ai-modelzoo-services를 사용한 빠른 시작](#quickstart-using-stm32ai-modelzoo-services) 섹션을 참조하세요.

이 README는 애플리케이션 개요를 제공합니다. 추가 문서는 [Doc](./Doc/) 폴더에서 확인할 수 있습니다.

---

## 목차

- [주요 기능](#features-demonstrated)
- [지원 하드웨어](#hardware-support)
- [도구 버전](#tools-version)
- [부트 모드](#boot-modes)
- [stm32ai-modelzoo-services를 사용한 빠른 시작](#quickstart-using-stm32ai-modelzoo-services)
- [Prebuilt 바이너리를 사용한 빠른 시작](#quickstart-using-prebuilt-binaries)
  - [STM32CubeProgrammer UI로 프로그래밍](#how-to-program-hex-files-using-stm32cubeprogrammer-ui)
  - [커맨드 라인으로 STM32N6570-DK 프로그래밍](#how-to-program-hex-files-on-stm32n6570-dk-using-command-line)
  - [커맨드 라인으로 NUCLEO-N657X0-Q 프로그래밍](#how-to-program-hex-files-on-nucleo-n657x0-q-using-command-line)
- [소스 코드를 사용한 빠른 시작](#quickstart-using-source-code)
  - [빌드 및 실행 - Dev Mode](#application-build-and-run---dev-mode)
    - [STM32CubeIDE](#stm32cubeide)
    - [Makefile](#makefile)
  - [빌드 및 실행 - Boot from Flash](#application-build-and-run---boot-from-flash)
    - [애플리케이션 빌드](#build-the-application)
      - [STM32CubeIDE](#stm32cubeide-1)
      - [Makefile](#makefile-1)
    - [외부 플래시에 펌웨어 프로그래밍](#program-the-firmware-in-the-external-flash)
- [새 버전의 ST Edge AI로 프로젝트 업데이트 방법](#how-to-update-my-project-with-a-new-version-of-st-edge-ai)
- [알려진 문제 및 제한 사항](#known-issues-and-limitations)

**문서 폴더:**

- [애플리케이션 개요](Doc/Application-Overview.md)
- [부트 개요](Doc/Boot-Overview.md)
- [카메라 빌드 옵션](Doc/Build-Options.md#cameras-module)
- [카메라 방향](Doc/Build-Options.md#camera-orientation)
- [화면비 모드](Doc/Build-Options.md#aspect-ratio-mode)
- [Neural-ART: 설명 및 동작](Doc/Neural-ART-Description-and-Operation.md)
- [양자화 모델 배포](Doc/Deploy-your-Quantized-Model.md)
- [STM32CubeProgrammer로 HEX 파일 프로그래밍](Doc/Program-Hex-Files-STM32CubeProgrammer.md)

---

## 주요 기능

- 순차적 애플리케이션 흐름
- NPU 가속 양자화 AI 모델 추론
- 듀얼 DCMIPP 파이프라인
- DCMIPP 크롭, 데시메이션, 다운스케일링
- DCMIPP ISP 사용
- LTDC 듀얼 레이어 구현
- 개발 모드
- 외부 플래시에서 부팅

---

## 지원 하드웨어

지원되는 개발 플랫폼:

- [STM32N6570-DK](https://www.st.com/en/evaluation-tools/stm32n6570-dk.html) Discovery 보드
  - 충분한 전원 공급을 위해 __USB-C to USB-C 케이블__을 사용하여 온보드 ST-LINK 디버그 어댑터(CN6)에 연결하세요.
  - xSPI 인터페이스에서 최대 속도(200MHz)를 달성하기 위해 xSPI IO에 OTP 퓨즈가 설정되어 있습니다.
- [NUCLEO-N657X0-Q](https://www.st.com/en/evaluation-tools/nucleo-n657x0-q.html) Nucleo 보드
  - 충분한 전원 공급을 위해 __USB-C to USB-C 케이블__을 사용하여 온보드 ST-LINK 디버그 어댑터(CN9)에 연결하세요.
  - xSPI 인터페이스에서 최대 속도(200MHz)를 달성하기 위해 xSPI IO에 OTP 퓨즈가 설정되어 있습니다.

![Board](_htmresc/STM32N6570-DK.png)
MB1854B IMX335가 장착된 STM32N6570-DK 보드.

지원되는 카메라 모듈:

- 제공된 IMX335 카메라 모듈
- [STEVAL-55G1MBI](https://www.st.com/en/evaluation-tools/steval-55g1mbi.html)
- [STEVAL-66GYMAI](https://www.st.com/en/evaluation-tools/steval-66gymai.html)
- [STEVAL-1943-MC1](https://www.st.com/en/evaluation-tools/steval-1943-mc1.html)

Nucleo 보드의 경우 다음 디스플레이 중 하나가 필요합니다:

- USB/UVC를 통한 데이터 전송을 위한 USB 호스트(USB OTG 포트 CN8 사용)

![Board](_htmresc/NUCLEO-N657X0-Q_USB_UVC.png)
USB/UVC 디스플레이가 장착된 NUCLEO-N657X0-Q 보드.

- [X-NUCLEO-GFX01M2](https://www.st.com/en/evaluation-tools/x-nucleo-gfx01m2.html) SPI 디스플레이

![Board](_htmresc/NUCLEO-N657X0-Q_SPI.png)
SPI 디스플레이가 장착된 NUCLEO-N657X0-Q 보드.

---

## 도구 버전

- [STM32CubeIDE](https://www.st.com/content/st_com/en/products/development-tools/software-development-tools/stm32-software-development-tools/stm32-ides/stm32cubeide.html) (__v1.17.0__)
- [STM32CubeProgrammer](https://www.st.com/en/development-tools/stm32cubeprog.html) (__v2.18.0__)
- [STEdgeAI](https://www.st.com/en/development-tools/stedgeai-core.html) (__v3.0.0__)

---

## 부트 모드

STM32N6 시리즈는 내부 플래시 메모리가 없습니다. 재부팅 후에도 펌웨어를 유지하려면 외부 플래시에 프로그래밍해야 합니다. 또는 펌웨어를 SRAM에 직접 로드할 수 있지만(개발 모드), 이 모드에서는 보드 전원을 끄면 프로그램이 사라집니다.

개발 모드(Development Mode): 디버그 세션 중 RAM에 펌웨어를 로드하거나 외부 플래시에 펌웨어를 프로그래밍할 때 사용합니다.

Boot from Flash: 외부 플래시에서 펌웨어를 부팅할 때 사용합니다.

|                  | STM32N6570-DK                                                                | NUCLEO-N657X0-Q                                                                  |
| -------------    | -------------                                                                |-----------------                                                                 |
| Boot from flash  | ![STM32N6570-DK Boot from flash](_htmresc/STM32N6570-DK_Boot_from_flash.png) | ![NUCLEO-N657X0-Q Boot from flash](_htmresc/NUCLEO-N657X0-Q_Boot_from_flash.png) |
| Development mode | ![STM32N6570-DK Development mode](_htmresc/STM32N6570-DK_Dev_mode.png)       | ![NUCLEO-N657X0-Q Development mode](_htmresc/NUCLEO-N657X0-Q_Dev_mode.png)       |

---

## stm32ai-modelzoo-services를 사용한 빠른 시작

이 애플리케이션은 [ModelZoo](https://github.com/STMicroelectronics/stm32ai-modelzoo-services/tree/main)의 배포 서비스에 필요한 C 기반 프로젝트입니다. ModelZoo를 사용하면 지원되는 모든 모델을 학습, 평가 및 자동 배포할 수 있습니다.

ModelZoo를 사용하여 모델을 배포하려면 STM32N6570-DK 또는 NUCLEO-N657X0-Q에 배포하는 방법에 대한 자세한 지침은 [STM32N6용 배포 README](https://github.com/STMicroelectronics/stm32ai-modelzoo-services/blob/main/object_detection/deployment/README_STM32N6.md)를 참조하세요.

__참고__: 이 C 기반 애플리케이션은 이미 [STM32N6 객체 감지 애플리케이션 코드 폴더](https://github.com/STMicroelectronics/stm32ai-modelzoo-services/tree/main/application_code/object_detection/STM32N6) 아래 ModelZoo 저장소에 포함되어 있습니다.

---

## Prebuilt 바이너리를 사용한 빠른 시작

Prebuilt 바이너리는 여러 바이너리의 조합입니다:
  - FSBL (First Stage Boot Loader, 플래시에서 RAM으로 애플리케이션을 로드)
  - 애플리케이션
  - 신경망 모델의 가중치

### STM32N6570-DK

보드의 외부 플래시를 프로그래밍하려면 다음 단계를 따르세요:

1. 보드를 [개발 모드](#boot-modes)로 설정합니다.
2. `Binary/STM32N6570-DK/STM32N6570-DK_GettingStarted_ObjectDetection.hex`를 프로그래밍합니다.
3. 보드를 [boot from flash 모드](#boot-modes)로 설정합니다.
4. 보드 전원을 껐다 켭니다(파워사이클).
5. 카메라 앞에 사람을 놓으면 감지됩니다.

### NUCLEO-N657X0-Q USB/UVC

보드의 외부 플래시를 프로그래밍하려면 다음 단계를 따르세요:

1. 보드를 [개발 모드](#boot-modes)로 설정합니다.
2. `Binary/NUCLEO-N657X0-Q/USB-UVC-Display/NUCLEO-N657X0-Q_GettingStarted_ObjectDetection-uvc.hex`를 프로그래밍합니다.
3. 보드를 [boot from flash 모드](#boot-modes)로 설정합니다.
4. RJ45 포트 옆의 USB OTG 포트(CN8)에 USB 케이블을 연결합니다. 반대쪽 끝을 USB/UVC를 통한 데이터 전송을 위해 USB 호스트(PC, USB 허브 등)에 연결합니다.
5. 보드 전원을 껐다 켭니다(파워사이클).
6. 호스트에서 카메라 애플리케이션을 시작합니다. Windows에서는 시작 메뉴에서 "카메라"를 검색하세요.
7. 카메라 앞에 사람을 놓으면 감지됩니다.

### NUCLEO-N657X0-Q SPI

보드의 외부 플래시를 프로그래밍하려면 다음 단계를 따르세요:

1. 보드를 [개발 모드](#boot-modes)로 설정합니다.
2. `Binary/NUCLEO-N657X0-Q/SPI-Display/NUCLEO-N657X0-Q_GettingStarted_ObjectDetection-spi.hex`를 프로그래밍합니다.
3. 보드를 [boot from flash 모드](#boot-modes)로 설정합니다.
4. 보드 전원을 껐다 켭니다(파워사이클).
5. 카메라 앞에 사람을 놓으면 감지됩니다.

---

### STM32CubeProgrammer UI를 사용하여 HEX 파일 프로그래밍 방법

[STM32CubeProgrammer로 HEX 파일 프로그래밍 방법](Doc/Program-Hex-Files-STM32CubeProgrammer.md)을 참조하세요.

---

### 커맨드 라인을 사용하여 STM32N6570-DK에 HEX 파일 프로그래밍 방법

STM32CubeProgrammer `bin` 폴더가 PATH에 있는지 확인하세요.

```bash
export DKEL="<STM32CubeProgrammer_N6 Install Folder>/bin/ExternalLoader/MX66UW1G45G_STM32N6570-DK.stldr"

STM32_Programmer_CLI -c port=SWD mode=HOTPLUG -el $DKEL -hardRst -w Binary/STM32N6570-DK/STM32N6570-DK_GettingStarted_ObjectDetection.hex
```

---

### 커맨드 라인을 사용하여 NUCLEO-N657X0-Q에 HEX 파일 프로그래밍 방법

STM32CubeProgrammer `bin` 폴더가 PATH에 있는지 확인하세요.

```bash
export NUEL="<STM32CubeProgrammer_N6 Install Folder>/bin/ExternalLoader/MX25UM51245G_STM32N6570-NUCLEO.stldr"

# USB/UVC
STM32_Programmer_CLI -c port=SWD mode=HOTPLUG -el $NUEL -hardRst -w Binary/NUCLEO-N657X0-Q/USB-UVC-Display/NUCLEO-N657X0-Q_GettingStarted_ObjectDetection-uvc.hex

# SPI
STM32_Programmer_CLI -c port=SWD mode=HOTPLUG -el $NUEL -hardRst -w Binary/NUCLEO-N657X0-Q/SPI-Display/NUCLEO-N657X0-Q_GettingStarted_ObjectDetection-spi.hex
```

---

## 소스 코드를 사용한 빠른 시작

애플리케이션을 빌드하고 실행하기 전에 `Model/<board_name>/network_data.hex`(모델 가중치 및 바이어스)를 프로그래밍해야 합니다. AI 모델을 변경하지 않는 한 한 번만 수행하면 됩니다. 자세한 내용은 [Prebuilt 바이너리를 사용한 빠른 시작](#quickstart-using-prebuilt-binaries)을 참조하세요.

부트 모드에 대한 자세한 내용은 [Boot Overview](Doc/Boot-Overview.md)를 참조하세요.

__참고__: NUCLEO-N657X0-Q 디스플레이 인터페이스를 선택하려면 CubeIDE에서 적절한 빌드 구성을 사용하거나 Makefile 옵션으로 `SCR_LIB_SCREEN_ITF=UVCL` 또는 `SCR_LIB_SCREEN_ITF=SPI`를 지정하세요(기본값은 UVCL).

---

### 애플리케이션 빌드 및 실행 - Dev Mode

보드를 [개발 모드](#boot-modes)로 설정합니다.

#### STM32CubeIDE

`Application/<board_name>/STM32CubeIDE/.project`를 더블클릭하여 STM32CubeIDE에서 프로젝트를 열고 빌드 후 실행합니다.

#### Makefile

`Application/<board_name>/`으로 이동하여 다음 명령어를 실행합니다(필요한 도구가 PATH에 있는지 확인):

1. 프로젝트 빌드:
    ```bash
    make -j8
    ```
2. STM32 타겟에 연결된 GDB 서버 시작:
    ```bash
    ST-LINK_gdbserver -p 61234 -l 1 -d -s -cp <path-to-stm32cubeprogramer-bin-dir> -m 1 -g
    ```
3. 별도의 터미널에서 펌웨어를 로드하는 GDB 세션 시작:
    ```bash
    $ arm-none-eabi-gdb build/Application/<board_name>/Project.elf
    (gdb) target remote :61234
    (gdb) monitor reset
    (gdb) load
    (gdb) continue
    ```

---

### 애플리케이션 빌드 및 실행 - Boot from Flash

보드를 [개발 모드](#boot-modes)로 설정합니다.

#### 애플리케이션 빌드

##### STM32CubeIDE

`Application/<board_name>/STM32CubeIDE/.project`를 더블클릭하여 STM32CubeIDE에서 프로젝트를 열고 빌드 후 실행합니다.

##### Makefile

필요한 도구가 PATH에 있는지 확인한 후 프로젝트를 빌드합니다:

```bash
make -j8
```

#### 외부 플래시에 펌웨어 프로그래밍

애플리케이션을 빌드한 후 바이너리 파일에 서명해야 합니다:

```bash
STM32_SigningTool_CLI -bin build/Application/<board_name>/Project.bin -nk -t ssbl -hv 2.3 -o build/Application/<board_name>/Project_sign.bin
```

서명된 바이너리를 `0x70100000` 주소에 프로그래밍하고, FSBL과 네트워크 파라미터도 함께 프로그래밍합니다.

STM32N6570-DK의 경우:

```bash
export DKEL="<STM32CubeProgrammer_N6 Install Folder>/bin/ExternalLoader/MX66UW1G45G_STM32N6570-DK.stldr"

# First Stage Boot Loader
STM32_Programmer_CLI -c port=SWD mode=HOTPLUG -el $DKEL -hardRst -w FSBL/ai_fsbl.hex

# 빌드 경로를 필요에 따라 조정하세요
STM32_Programmer_CLI -c port=SWD mode=HOTPLUG -el $DKEL -hardRst -w build/Application/STM32N6570-DK/Project_sign.bin 0x70100000

# 네트워크 파라미터
STM32_Programmer_CLI -c port=SWD mode=HOTPLUG -el $DKEL -hardRst -w Model/STM32N6570-DK/network_data.hex
```

NUCLEO-N657X0-Q의 경우:

```bash
export NUEL="<STM32CubeProgrammer_N6 Install Folder>/bin/ExternalLoader/MX25UM51245G_STM32N6570-NUCLEO.stldr"

# First Stage Boot Loader
STM32_Programmer_CLI -c port=SWD mode=HOTPLUG -el $NUEL -hardRst -w FSBL/ai_fsbl.hex

# 빌드 경로를 필요에 따라 조정하세요
STM32_Programmer_CLI -c port=SWD mode=HOTPLUG -el $NUEL -hardRst -w build/Application/NUCLEO-N657X0-Q/Project_sign.bin 0x70100000

# 네트워크 파라미터
STM32_Programmer_CLI -c port=SWD mode=HOTPLUG -el $NUEL -hardRst -w Model/NUCLEO-N657X0-Q/network_data.hex
```

__참고__: `fsbl`과 `network_data.hex`가 이미 프로그래밍된 경우 애플리케이션 바이너리만 프로그래밍하면 됩니다.

보드를 [boot from flash](#boot-modes) 모드로 설정하고 파워사이클하면 외부 플래시에서 부팅됩니다.

---

## 새 버전의 ST Edge AI로 프로젝트 업데이트 방법

이 프로젝트에 포함된 신경망 모델 파일(`network.c/h`, `stai_network.c/h` 등)은 [STEdgeAI](https://www.st.com/en/development-tools/stedgeai-core.html) 버전 3.0.0을 사용하여 생성되었습니다.

다른 버전의 STEdgeAI를 사용하여 이 모델 파일을 생성하면 다음과 같은 컴파일 오류가 발생할 수 있습니다:  
`Possible mismatch in ll_aton library used`.

이 오류가 발생하면 [새 버전의 ST Edge AI Core로 프로젝트를 업데이트하는 방법](https://stedgeai-dc.st.com/assets/embedded-docs/stneuralart_faqs_update_version.html)에 대한 STEdgeAI 지침을 따르세요.

---

## 알려진 문제 및 제한 사항

- 신경망 입력에 대해 RGB888 형식만 테스트되었습니다.
- 신경망 입력에 대해 UINT8 형식만 지원됩니다.
