# HMIS

Store patient records and generate a monthly HMIS 105 report for your medical facility.

![HMIS Screenshot](./images/hmis.png)
![HMIS Screenshot](./images/hmis_register.png)

This software is meant to help you aggregate data for attendances and diagnoses only. 
It is not a complete hospital management system.

If you are interested in a complete hospital system, check out **[Eclinic HMS](https://abiiranathan.github.io/eclinichms)** and send me an email at **nabiira2by2@gmail.com**.

## Features
- [x] Register Patients with Serial No, Sex, Age range and one or more diagnoses.
- [x] Auto-generate HMIS 105 report for attendances and diagnoses
- [x] View stored report depending on the selected month.
- [x] Register new diagnoses (even those not on standard HMIS 105 forms)
- [x] Antenatal care register with monthly ANC indicators and DOCX export
- [x] Full monthly MCH report (family planning, ANC, maternity, YCC, immunization, screening and narrative sections) with DOCX export
- [x] Use **sqlite3**, **mysql** or **postgresql** databases.
- [x] Ready to use Installers for the Windows x64 and Linux x64 app image.

## Installation:
1. Download the latest installer for windows from the releases page at https://github.com/abiiranathan/hmis/releases or the linux archive that contains the .AppImage.

### Linux installation script
Install the latest Linux x64 AppImage as `hmis` in `~/.local/bin`:

```bash
curl -fsSL https://raw.githubusercontent.com/abiiranathan/hmis/main/install.sh | bash
```

To install into a different directory (for example `/usr/local/bin`), pass it as
an argument:

```bash
curl -fsSL https://raw.githubusercontent.com/abiiranathan/hmis/main/install.sh | bash -s -- /usr/local/bin
```

Installing into a system directory such as `/usr/local/bin` may require `sudo`.

You can also set `INSTALL_DIR` instead of passing an argument. The script downloads
the latest `HMIS_<version>_Linux_x64.tar.gz` release, extracts the AppImage, and
installs it as `hmis`. It also installs an **HMIS** desktop entry and icon so the
app appears in your application launcher. You can inspect the script before
running it at `install.sh` in the repository root.

## Dependencies
The Linux App image requires libfuse to run.

Install with:

```bash
sudo apt install libfuse2
```

On archlinux, install with:
```bash
sudo pacman -S fuse2
```
   
## Database configuration
HMIS supports 3 database drivers.

### Configuring sqlite3

sqlite3 is the default driver. A database called **hmis.sqlite3** will be created in the HOME directory. The name is not customizable.

### Configuring Postgres database
You need to set environment variables for the driver and postgres connection options.

On windows, you set the environment variables in settings.
Below are variables to be set.
```txt
PGDATABASE=hmis            # The database name to connect to
PGUSER=postgres_user       # replace with connecting user      
PGPASSWORD=password        # replace with password of user
PGHOST=127.0.1             # This is the default and can be skipped.
PGPORT=5432                # This is the default and can be skipped.
HMIS_DB_DRIVER=postgresql  # MUST be set for us to use postgres.
```

### Configuring mysql database
You need to set environment variables for the driver and mysql connection options.

On windows, you set the environment variables in settings.
Below are variables to be set.
```txt
MYSQL_DATABASE=hmis       # The database name to connect to.
MYSQL_HOST=postgres_user  # replace with connecting user      
MYSQL_USER=password       # replace with password of user
MYSQL_PASSWORD=127.0.1    # This is the default and can be skipped.
MYSQL_PORT=3306           # This is the default and can be skipped.
HMIS_DB_DRIVER=mysql      # MUST be set for us to use mysql.
```

---
### Features to be implemented.
* Charts for attendence statistics, diagnoses.
* Integrated HAART register and reports.
* Antenatal register and reports.
* User authentication.

---

Feel free to submit pull requests and file bugs.

<center style="display: flex; gap: 1rem;">
Technology: Qt6

|

Language: C++

</center>
